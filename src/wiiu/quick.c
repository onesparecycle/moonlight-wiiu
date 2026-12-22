// SPDX-License-Identifier: GPL-3.0-or-later
#include "quick.h"
#include "font.h"

#include <stdatomic.h>
#include <vpad/input.h>

enum phase { CLOSED, OPENING, PANEL, CONFIRM_QUIT, CLOSING, DISCONNECT, QUIT };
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
static atomic_uint session_generation;

void quick_reset(bool steam, bool overlay_enabled) {
  struct quick_state initial = { CLOSED, RESUME, 100, (overlay_enabled ? SHOW_HUD : NO_HUD) | (steam ? STEAM : 0) };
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
      if (!trigger) return true;
      handle_panel(&next, trigger);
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
bool quick_hud_visible(void) { return (atomic_load(&current).flags & SHOW_HUD) != 0; }

int quick_stop(void) {
  uint8_t phase = atomic_load(&current).phase;
  if (phase == DISCONNECT) return QUICK_DISCONNECT;
  if (phase == QUIT) return QUICK_QUIT;
  return QUICK_CONTINUE;
}

#define QUICK_BASE 0x0B101B
#define QUICK_EDGE 0x304462
#define QUICK_ROW 0x17253E
#define QUICK_FOCUS 0x223F57
#define QUICK_TEXT 0xF5F8FF
#define QUICK_HINT 0xB6C7E4
#define QUICK_ACCENT 0x7AF2DC
#define QUICK_WARNING 0xFFC29A

enum { PANEL_X = 624, PANEL_Y = 74, PANEL_WIDTH = 592, PANEL_HEIGHT = 572 };

static void draw_panel(struct quick_state state) {
  static const char *titles[] = { "Resume", "Performance HUD", "Volume", "Disconnect", "Quit host app" };
  int x = PANEL_X;
  Font_Label(x + 32, PANEL_Y + 67, 43, PANEL_WIDTH - 64, QUICK_TEXT, "Quick controls");
  Font_Box(x + 32, PANEL_Y + 91, PANEL_WIDTH - 64, 2, 1, QUICK_EDGE);

  for (int i = 0; i < row_count(state); ++i) {
    int y = PANEL_Y + 111 + i * 70;
    bool selected = i == state.row;
    Font_Box(x + 26, y, PANEL_WIDTH - 52, 59, 12, selected ? QUICK_FOCUS : QUICK_ROW);
    if (selected) Font_Box(x + 26, y + 9, 6, 41, 3, QUICK_ACCENT);
    Font_Label(x + 49, y + 41, 30, 278, QUICK_TEXT, titles[i]);
    if (i == HUD) {
      Font_Label(x + 374, y + 40, 28, 144, QUICK_ACCENT, state.flags & NO_HUD ? "Disabled" : state.flags & SHOW_HUD ? "On" : "Off");
    } else if (i == VOLUME) {
      char volume[8];
      snprintf(volume, sizeof volume, "%u%%", (unsigned)state.volume);
      Font_Box(x + 348, y + 27, 105, 6, 3, QUICK_EDGE);
      if (state.volume) Font_Box(x + 348, y + 27, 105 * state.volume / 100, 6, 3, QUICK_ACCENT);
      Font_Label(x + 461, y + 40, 27, 92, QUICK_ACCENT, volume);
    }
  }
  Font_Box(x + 32, PANEL_Y + 471, PANEL_WIDTH - 64, 2, 1, QUICK_EDGE);
  Font_Label(x + 32, PANEL_Y + 520, 25, PANEL_WIDTH - 64, QUICK_HINT,
             state.row == VOLUME ? "L/R or Left/Right  Adjust    B  Resume" : "Up/Down  Move    A  Select    B  Resume");
}

static void draw_quit(void) {
  int x = PANEL_X + 32;
  int width = PANEL_WIDTH - 64;
  Font_Label(x, PANEL_Y + 143, 43, width, QUICK_TEXT, "Quit host app?");
  Font_Label(x, PANEL_Y + 210, 29, width, QUICK_HINT, "Sunshine will close the active app.");
  Font_Label(x, PANEL_Y + 252, 29, width, QUICK_HINT, "Unsaved progress may be lost.");
  Font_Box(x, PANEL_Y + 335, width, 72, 12, QUICK_ROW);
  Font_Label(x + 20, PANEL_Y + 383, 29, width - 40, QUICK_WARNING, "X Quit host app");
  Font_Label(x + 20, PANEL_Y + 464, 27, width - 40, QUICK_HINT, "B Back");
}

bool quick_prepare(void) {
  static struct quick_state rendered;
  static unsigned rendered_generation;
  struct quick_state state = atomic_load(&current);
  if (state.phase != OPENING && state.phase != PANEL && state.phase != CONFIRM_QUIT) {
    rendered.phase = CLOSED;
    return false;
  }
  // Opening and navigating the panel share the same appearance.
  if (state.phase == OPENING) state.phase = PANEL;
  unsigned generation = atomic_load(&session_generation);
  if (rendered_generation == generation && rendered.phase == state.phase &&
      rendered.row == state.row && rendered.volume == state.volume && rendered.flags == state.flags)
    return true;

  Font_BeginCanvas();
  Font_Box(PANEL_X, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT, 26, QUICK_EDGE);
  Font_Box(PANEL_X + 2, PANEL_Y + 2, PANEL_WIDTH - 4, PANEL_HEIGHT - 4, 24, QUICK_BASE);
  if (state.phase == CONFIRM_QUIT) draw_quit();
  else draw_panel(state);
  Font_EndCanvas();
  rendered = state;
  rendered_generation = generation;
  return true;
}
