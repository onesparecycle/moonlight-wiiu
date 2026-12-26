// SPDX-License-Identifier: GPL-3.0-or-later
#include "quick.h"
#include "trial.h"
#include "dsu_server.h"
#include "system_ui.h"

#include <stdatomic.h>
#include <string.h>
#include <vpad/input.h>

enum phase { CLOSED, OPENING, PANEL, CHART, PREVIEW, UV_POINT, UV_ADAPTIVE, CONFIRM_QUIT, CLOSING, DISCONNECT, QUIT };
enum row { RESUME, HUD, VOLUME, DISCONNECT_ROW, QUIT_ROW, ROW_COUNT };
enum flags { SHOW_HUD = 1, STEAM = 2, NO_HUD = 4 };

// Only the input worker changes the state during a stream. The renderer and
// audio worker read a coherent snapshot using the Wii U's 32-bit atomics.
struct quick_state {
  uint8_t phase;
  uint8_t row;
  uint8_t volume;
  uint8_t flags;
};
_Static_assert(sizeof(struct quick_state) == sizeof(uint32_t), "quick controls state size");
static _Atomic(struct quick_state) current = { CLOSED, RESUME, 100, SHOW_HUD };
static atomic_uint session_generation, lab_mode;
#include "lab_target.h"

// Single producer on Live's main thread. Only the normal input worker
// consumes a pulse. A busy controller cancels rather than defers a press.
static atomic_uint pending_tap, tap_id;
static uint64_t release_ms;
static bool previous_x;

void quick_physical(bool down) {
  if (down && !previous_x && atomic_load(&lab_mode)==24 && atomic_load(&tap_id)<12)
    atomic_fetch_add(&tap_id,1);
  previous_x=down;
}

bool quick_pulse(uint64_t ms, bool neutral) {
  unsigned next=atomic_exchange(&pending_tap,0);
  if (!neutral || atomic_load(&lab_mode)!=22) {
    release_ms=0;
    return false;
  }
  if (next) {
    release_ms=ms+80;
    atomic_store(&tap_id,next);
  }
  return ms<release_ms;
}

bool quick_lab(const char *action) {
  if (!strcmp(action,"tap")) {
    unsigned next=atomic_load(&tap_id)+1, empty=0;
    return atomic_load(&lab_mode)==22 && next<=12 &&
      atomic_compare_exchange_strong(&pending_tap,&empty,next);
  }
  for (unsigned i=0;i<sizeof lab_commands/sizeof *lab_commands;i++)
    if (!strcmp(action,lab_commands[i])) {
      atomic_store(&pending_tap,0);
      if (i==22 || i==24) atomic_store(&tap_id,0);
      atomic_store(&lab_mode,i);
      return true;
    }
  return false;
}

static void lab_tag(int x,int y,int id) {
  Font_Box(x-60,y-60,120,120,0,0xffffff);
  Font_Box(x-48,y-48,96,96,0,0);
  for (int j=0;j<16;j++) if (lab_bits[id] & (1u<<j))
    Font_Box(x-32+j%4*16,y-32+j/4*16,16,16,0,0xffffff);
}

static void lab_canvas(unsigned mode, unsigned id) {
  Font_BeginCanvas();
  if (mode==1 || mode==11 || (mode>=12 && mode<22 && !(mode%2))) {
    for (int i=0;i<60;i++)
      Font_Box(i%10*128,i/10*120,128,120,0,mode>=12 ? optical_fields[(mode-12)/2] : lab_palette[i]);
    lab_tag(64,60,0);
    lab_tag(1216,60,1);
    lab_tag(1216,660,2);
    lab_tag(64,660,3);
  }
  if (mode==22 || mode==24) {
    // Complementary 4-bit event ID on either side of the streamed bars.
    for (unsigned i=0;i<4;i++) {
      unsigned color=(id>>i)&1 ? 0xffffff : 0;
      Font_Box(8,200+i*80,112,80,0,color);
      Font_Box(1160,200+i*80,112,80,0,0xffffff^color);
    }
  }
  lab_tag(576,60,mode+3);
  Font_EndCanvas();
}
static const char *(*quick_lookup)(const char *);

void quick_set_lookup(const char *(*lookup)(const char *)) {
  quick_lookup = lookup;
  atomic_fetch_add(&session_generation, 1);
}

static const char *quick_text(const char *label) {
  return quick_lookup ? quick_lookup(label) : label;
}

void quick_reset(bool steam, bool overlay_enabled) {
  struct quick_state initial = { CLOSED, RESUME, 100, (overlay_enabled ? SHOW_HUD : NO_HUD) | (steam ? STEAM : 0) };
  atomic_store(&pending_tap,0);
  atomic_store(&tap_id,0);
  release_ms=0;
  previous_x=false;
  atomic_store(&lab_mode,0);
  atomic_store(&current, initial);
  atomic_fetch_add(&session_generation, 1);
}

static int row_count(struct quick_state state) {
  return state.flags & STEAM ? ROW_COUNT - 1 : ROW_COUNT;
}

static void select_row(struct quick_state *next) {
  switch (next->row) {
    case RESUME: next->phase = CLOSING; break;
    case HUD: if (!(next->flags & NO_HUD)) next->flags ^= SHOW_HUD; break;
    case DISCONNECT_ROW: next->phase = DISCONNECT; break;
    case QUIT_ROW: next->phase = CONFIRM_QUIT; break;
    default: break;
  }
}

static void handle_panel(struct quick_state *next, uint32_t trigger) {
  if (trigger & VPAD_BUTTON_B) {
    next->phase = CLOSING;
  } else if (next->row == RESUME && trigger == VPAD_BUTTON_RIGHT) {
    next->phase = CHART;
  } else if (trigger == VPAD_BUTTON_Y && metrics_trial_progress() != TRIAL_OFF) {
    metrics_restart_trial();
    next->phase = CLOSING;
  } else if (trigger & (VPAD_BUTTON_UP | VPAD_BUTTON_DOWN)) {
    int count = row_count(*next);
    int step = trigger & VPAD_BUTTON_UP ? -1 : 1;
    next->row = (next->row + step + count) % count;
  } else if (trigger & VPAD_BUTTON_A) {
    select_row(next);
  } else if (next->row == VOLUME) {
    const uint32_t lower = VPAD_BUTTON_L | VPAD_BUTTON_LEFT;
    const uint32_t raise = VPAD_BUTTON_R | VPAD_BUTTON_RIGHT;
    int volume = next->volume;
    if (trigger & lower) volume -= 5;
    if (trigger & raise) volume += 5;
    if (volume >= 0 && volume <= 100) next->volume = volume;
  }
}

bool quick_input(uint32_t hold, uint32_t trigger) {
  static const uint32_t combo = VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_PLUS;
  struct quick_state next = atomic_load(&current);
  switch (next.phase) {
    case CLOSED:
      if ((hold & combo) != combo || !(trigger & combo)) return false;
      next.row = RESUME;
      next.phase = OPENING;
      break;
    case OPENING:
      if (hold || trigger) return true;
      next.phase = PANEL;
      break;
    case PANEL:
      // Take priority over any simultaneous selection or shortcut.
      if (hold & VPAD_BUTTON_X) {
        next.phase = PREVIEW;
        break;
      }
      if (trigger & VPAD_BUTTON_X) return true;
      if (next.row == RESUME && (trigger == VPAD_BUTTON_L || trigger == VPAD_BUTTON_R)) {
        next.phase = trigger == VPAD_BUTTON_L ? UV_POINT : UV_ADAPTIVE;
        break;
      }
      if (!trigger) return true;
      handle_panel(&next, trigger);
      break;
    case CHART:
      if (!(trigger & (VPAD_BUTTON_B | VPAD_BUTTON_LEFT))) return true;
      next.phase = OPENING;
      break;
    case UV_POINT:
    case UV_ADAPTIVE:
    case PREVIEW:
      if (hold & (next.phase == UV_POINT ? VPAD_BUTTON_L :
                  next.phase == UV_ADAPTIVE ? VPAD_BUTTON_R : VPAD_BUTTON_X)) return true;
      // Restore the same row immediately. If other buttons are still down,
      // reuse the opening gate to swallow them until everything is up.
      next.phase = (hold || trigger) ? OPENING : PANEL;
      break;
    case CONFIRM_QUIT:
      if (trigger & VPAD_BUTTON_B) next.phase = PANEL;
      else if (trigger & VPAD_BUTTON_X) next.phase = QUIT;
      else return true;
      break;
    case CLOSING:
      if (hold || trigger) return true;
      next.phase = CLOSED;
      break;
    case DISCONNECT:
    case QUIT:
      return true;
  }
  atomic_store(&current, next);
  return true;
}

bool quick_blocked(void) { return atomic_load(&current).phase != CLOSED; }
int quick_volume(void) { return atomic_load(&current).volume; }
bool quick_legacy_preview(void) { return atomic_load(&current).phase == PREVIEW; }

static bool hud_visible(struct quick_state state) {
  return state.phase != UV_POINT && state.phase != UV_ADAPTIVE && state.phase != CHART && state.phase != PREVIEW && (state.flags & SHOW_HUD);
}

bool quick_hud_visible(void) { return hud_visible(atomic_load(&current)); }

int quick_stop(void) {
  uint8_t phase = atomic_load(&current).phase;
  if (phase == DISCONNECT) return QUICK_DISCONNECT;
  if (phase == QUIT) return QUICK_QUIT;
  return QUICK_CONTINUE;
}

enum { PANEL_X = 624, PANEL_Y = 56, PANEL_WIDTH = 592, PANEL_HEIGHT = 608 };

static void draw_panel(struct quick_state state, enum DsuStatus dsu, int progress) {
  static const char *titles[] = { "Resume", "Performance HUD", "Volume", "Disconnect", "Quit host app" };
  int x = PANEL_X;
  if (dsu == DSU_INACTIVE) {
    Font_Label(x + 32, PANEL_Y + 67, 43, PANEL_WIDTH - 64, UI_INK, quick_text("Quick controls"));
  } else {
    bool ready = dsu == DSU_SUBSCRIBED;
    Font_Label(x + 32, PANEL_Y + 64, 36, 280, UI_INK, quick_text("Quick controls"));
    Font_Box(x + 322, PANEL_Y + 45, 14, 14, 7, ready ? 0x18896F : UI_WARNING);
    Font_Label(x + 346, PANEL_Y + 61, 24, PANEL_WIDTH - 378,
               ready ? UI_ACCENT : UI_WARNING, quick_text(ready ? "DSU subscribed" : "Waiting for DSU"));
  }
  Font_Box(x + 32, PANEL_Y + 91, PANEL_WIDTH - 64, 2, 1, UI_EDGE);

  for (int i = 0; i < row_count(state); ++i) {
    int y = PANEL_Y + 111 + i * 70;
    bool selected = i == state.row;
    ui_face(ui_rect(x + 26, y, PANEL_WIDTH - 52, 59), 18, selected ? UI_SELECTED : UI_NORMAL);
    Font_Label(x + 49, y + 41, 30, 278, UI_INK, quick_text(titles[i]));
    if (i == RESUME) {
      Font_Label(x + 318, y + 40, 24, 240, UI_ACCENT, quick_text("Right  RGB chart"));
    } else if (i == HUD) {
      Font_Label(x + 374, y + 40, 28, 175, UI_ACCENT, quick_text(state.flags & NO_HUD ? "Disabled" : state.flags & SHOW_HUD ? "On" : "Off"));
    } else if (i == VOLUME) {
      char volume[8];
      snprintf(volume, sizeof volume, "%u%%", (unsigned)state.volume);
      Font_Box(x + 348, y + 27, 105, 6, 3, UI_EDGE);
      if (state.volume) Font_Box(x + 348, y + 27, 105 * state.volume / 100, 6, 3, UI_ACCENT);
      Font_Label(x + 461, y + 40, 27, 92, UI_ACCENT, volume);
    }
  }
  Font_Box(x + 32, PANEL_Y + 471, PANEL_WIDTH - 64, 2, 1, UI_EDGE);
  if (progress != TRIAL_OFF) {
    char text[48];
    if (progress == TRIAL_WAITING) snprintf(text, sizeof text, "%s", quick_text("Waiting for video"));
    else if (progress < TRIAL_WARMUP) snprintf(text, sizeof text, "%s %d / %d %s", quick_text("Warmup"), progress, TRIAL_WARMUP, quick_text("s"));
    else if (progress < TRIAL_TOTAL) snprintf(text, sizeof text, "%s %d / %d %s", quick_text("Test"), progress - TRIAL_WARMUP, TRIAL_SECONDS, quick_text("s"));
    else snprintf(text, sizeof text, "%s", quick_text("Test complete"));
    Font_Label(x + 32, PANEL_Y + 508, 24, 288, UI_ACCENT, text);
    Font_Label(x + 343, PANEL_Y + 508, 24, 220, UI_MUTED, quick_text("Y  Restart test"));
  }
  int hints = PANEL_Y + (progress == TRIAL_OFF ? 530 : 544);
  Font_Label(x + 32, hints, 25, PANEL_WIDTH - 64, UI_MUTED,
             quick_text(state.row == VOLUME ? "L/R or Left/Right  Adjust    B  Resume" : "Up/Down  Move    A  Select    B  Resume"));
  Font_Label(x + 32, hints + 36, 24, state.row == RESUME ? 267 : PANEL_WIDTH - 64, UI_MUTED, quick_text("Hold X · RC3.9"));
  if (state.row == RESUME)
    Font_Label(x + 307, hints + 36, 24, 255, UI_ACCENT, quick_text("L point / R adaptive"));
}

// Native RGB overlay bypasses stream conversion. Leave the left side
// visible for direct comparison with the host's SDR reference page.
static void draw_chart(void) {
  const int gray[] = {0, 4, 8, 12, 16, 20, 24, 32, 48, 64, 128, 191, 207, 223,
                      227, 231, 235, 239, 243, 251, 255};
  const uint32_t bars[] = {0xbfbf00,0x00bfbf,0x00bf00,0xbf00bf,0xbf0000,0x0000bf,0xbfbfbf};
  Font_Label(660,122,34,518,UI_INK,quick_text("Local RGB reference"));
  for (int i=0;i<28;i++) {
    int x=661+i%7*74, y=155+i/7*105;
    uint32_t rgb=i<21 ? gray[i]*0x010101u : bars[i-21];
    Font_Box(x,y,74,67,0,rgb);
    if (i<21) {
      char text[12];
      snprintf(text,sizeof text,"%d",gray[i]);
      Font_Label(x+6,y+94,24,68,UI_INK,text);
    }
  }
  Font_Label(661,591,24,515,UI_MUTED,quick_text("Compare with the host SDR chart."));
  Font_Label(661,634,26,515,UI_ACCENT,quick_text("B Back"));
}

static void draw_quit(void) {
  int x = PANEL_X + 32;
  int width = PANEL_WIDTH - 64;
  Font_Label(x, PANEL_Y + 143, 43, width, UI_INK, quick_text("Quit host app?"));
  Font_Label(x, PANEL_Y + 210, 29, width, UI_MUTED, quick_text("Sunshine will close the active app."));
  Font_Label(x, PANEL_Y + 252, 29, width, UI_MUTED, quick_text("Unsaved progress may be lost."));
  Font_Box(x, PANEL_Y + 335, width, 72, 12, UI_PAPER);
  Font_Label(x + 20, PANEL_Y + 383, 29, width - 40, UI_WARNING, quick_text("X Quit host app"));
  Font_Label(x + 20, PANEL_Y + 464, 27, width - 40, UI_MUTED, quick_text("B Back"));
}

static bool prepare_panel(struct quick_state state) {
  static struct quick_state rendered;
  static unsigned rendered_generation;
  static enum DsuStatus rendered_dsu;
  static int rendered_progress;
  if (state.phase != CHART && state.phase != OPENING && state.phase != PANEL && state.phase != CONFIRM_QUIT) {
    rendered.phase = CLOSED;
    return false;
  }
  // Opening and navigating the panel share the same appearance.
  if (state.phase == OPENING) state.phase = PANEL;
  unsigned generation = atomic_load(&session_generation);
  enum DsuStatus dsu = state.phase == PANEL ? dsu_status() : DSU_INACTIVE;
  int progress = state.phase == PANEL ? metrics_trial_progress() : TRIAL_OFF;
  if (rendered_progress == progress && rendered_generation == generation && rendered_dsu == dsu && rendered.phase == state.phase &&
      rendered.row == state.row && rendered.volume == state.volume && rendered.flags == state.flags)
    return true;

  Font_BeginCanvas();
  ui_face(ui_rect(PANEL_X, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT), 26, UI_NORMAL);
  if (state.phase == CHART) draw_chart();
  else if (state.phase == CONFIRM_QUIT) draw_quit();
  else draw_panel(state, dsu, progress);
  Font_EndCanvas();
  rendered = state;
  rendered_dsu = dsu;
  rendered_progress = progress;
  rendered_generation = generation;
  return true;
}

struct quick_frame quick_prepare_frame(void) {
  struct quick_state state = atomic_load(&current);
  static unsigned cached, generation;
  unsigned mode = atomic_load(&lab_mode);
  if (mode && state.phase==CLOSED) {
    unsigned gen = atomic_load(&session_generation);
    prepare_panel(state); // invalidate cached quick panel
    unsigned id=(mode==22 || mode==24) ? atomic_load(&tap_id) : 0;
    unsigned key=mode|(id<<8);
    if (cached!=key || generation!=gen) lab_canvas(mode,id);
    cached=key;
    generation=gen;
    return (struct quick_frame){ .panel=true, .lab=mode, .legacy=mode==10 };
  }
  cached=0;
  return (struct quick_frame){ .panel = prepare_panel(state), .hud = hud_visible(state), .legacy = state.phase == PREVIEW,
                              .chroma = state.phase == UV_ADAPTIVE ? 1 : state.phase == UV_POINT ? -1 : 0 };
}

bool quick_prepare(void) { return quick_prepare_frame().panel; }
