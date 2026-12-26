#include "font.h"
#include "quick.h"
#include "trial.h"
static int trial_time=TRIAL_OFF, restarts;
int metrics_trial_progress(void) {return trial_time;}
void metrics_restart_trial(void) {++restarts;}
#include "dsu_server.h"
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <vpad/input.h>

#define COMBO (VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_PLUS)
#define PRESS(button) assert(quick_input(VPAD_BUTTON_##button, VPAD_BUTTON_##button))

static bool canvas, quit_label, confirm_label, preview_label;
static bool subscribed_label, waiting_label;
static _Atomic(enum DsuStatus) status;
enum DsuStatus dsu_status(void) { return atomic_load(&status); }
static int canvases, labels;

void Font_BeginCanvas(void) {
  assert(!canvas);
  canvas = true;
  quit_label = confirm_label = preview_label = false;
  subscribed_label = waiting_label = false;
  ++canvases;
}

void Font_EndCanvas(void) {
  assert(canvas);
  canvas = false;
}

void Font_Box(int x, int y, int width, int height, int radius, uint32_t rgb) {
  (void)radius;
  (void)rgb;
  assert(canvas && x >= 0 && y >= 0 && width > 0 && height > 0);
  assert(x + width <= FONT_BUFFER_WIDTH && y + height <= FONT_BUFFER_HEIGHT);
}

void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text) {
  (void)rgb;
  assert(canvas && x > 0 && y > 0 && size >= 24 && width > 0 && text && *text);
  assert(x + width < FONT_BUFFER_WIDTH && y < FONT_BUFFER_HEIGHT);
  if (!strcmp(text, "Quit host app")) quit_label = true;
  if (strstr(text, "X Quit")) confirm_label = true;
  if (!strcmp(text, "Hold X · RC3.9")) preview_label = true;
  if (!strcmp(text, "DSU subscribed")) subscribed_label = true;
  if (!strcmp(text, "Waiting for DSU")) waiting_label = true;
  ++labels;
}

static void open_panel(void) {
  assert(!quick_blocked());
  assert(!quick_input(COMBO, 0));
  assert(quick_input(COMBO, VPAD_BUTTON_PLUS));
  assert(quick_blocked());
  assert(quick_input(VPAD_BUTTON_DOWN, VPAD_BUTTON_DOWN));
  assert(quick_input(0, 0));
  assert(quick_prepare() && !canvas && preview_label);
}

static void release_close(void) {
  assert(!quick_prepare() && quick_blocked());
  assert(quick_input(VPAD_BUTTON_L, 0));
  assert(quick_input(COMBO, VPAD_BUTTON_PLUS));
  assert(quick_input(VPAD_BUTTON_A, 0));
  assert(quick_input(0, 0));
  assert(!quick_blocked());
  assert(!quick_input(VPAD_BUTTON_Y, VPAD_BUTTON_Y));
}

static void panel_controls(void) {
  quick_reset(false,true);
  assert(!quick_prepare() && !quick_blocked() && quick_stop() == 0);
  assert(quick_hud_visible() && quick_volume() == 100);
  open_panel();
  assert(quit_label && !confirm_label && canvases == 1 && labels > 5);
  PRESS(DOWN);
  PRESS(A);
  assert(!quick_hud_visible());
  assert(quick_prepare() && canvases == 2);
  assert(quick_prepare() && canvases == 2);
  PRESS(DOWN);
  PRESS(L);
  assert(quick_volume() == 95);
  assert(quick_input(VPAD_BUTTON_L, 0) && quick_volume() == 95);
  PRESS(LEFT);
  assert(quick_volume() == 90);
  for (int i = 0; i < 50; ++i) PRESS(LEFT);
  assert(quick_volume() == 0);
  PRESS(RIGHT);
  assert(quick_volume() == 5);
  for (int i = 0; i < 50; ++i) PRESS(R);
  assert(quick_volume() == 100);
  PRESS(B);
  release_close();
  open_panel();
  assert(!quick_hud_visible() && quick_volume() == 100);
  PRESS(A);
  release_close();
}

static void check_preview(bool active, bool saved_hud) {
  struct quick_frame frame = quick_prepare_frame();
  assert(frame.legacy == active && frame.panel == !active && frame.hud == (saved_hud && !active));
  assert(quick_legacy_preview() == active && quick_hud_visible() == frame.hud);
  assert(quick_prepare() == frame.panel && quick_blocked() && quick_stop() == QUICK_CONTINUE);
  if (!active) assert(preview_label && !confirm_label);
}

static void color_preview(void) {
  quick_reset(false, true);
  assert(!quick_input(VPAD_BUTTON_X, VPAD_BUTTON_X) && !quick_legacy_preview());
  assert(quick_input(COMBO | VPAD_BUTTON_X, COMBO));
  assert(quick_input(VPAD_BUTTON_X, 0));
  check_preview(false, true); // Still releasing the opening chord.
  assert(quick_input(0, 0));
  trial_time = TRIAL_WARMUP;
  uint32_t other = VPAD_BUTTON_A | VPAD_BUTTON_B | VPAD_BUTTON_Y | VPAD_BUTTON_DOWN;
  assert(quick_input(other | VPAD_BUTTON_X, other | VPAD_BUTTON_X));
  check_preview(true, true);
  assert(quick_input(VPAD_BUTTON_X, 0));
  assert(quick_input(VPAD_BUTTON_X | VPAD_BUTTON_Y, VPAD_BUTTON_Y));
  check_preview(true, true);
  assert(quick_input(other, other)); // No restart, resume, move or select on release.
  check_preview(false, true);
  PRESS(A);
  check_preview(false, true);
  assert(quick_input(0, 0) && !restarts);
  trial_time = TRIAL_OFF;
  PRESS(DOWN);
  PRESS(A); // The original selection was Resume. Now the HUD is manually off.
  check_preview(false, false);
  PRESS(X);
  check_preview(true, false);
  assert(quick_input(0, 0));
  check_preview(false, false);
  PRESS(DOWN);
  PRESS(L);
  assert(quick_input(VPAD_BUTTON_X | VPAD_BUTTON_R, VPAD_BUTTON_R));
  check_preview(true, false);
  assert(quick_input(0, 0) && quick_volume() == 95);
  PRESS(L);
  assert(quick_volume() == 90);
  PRESS(DOWN); // Disconnect
  assert(quick_input(VPAD_BUTTON_X | VPAD_BUTTON_A, VPAD_BUTTON_X | VPAD_BUTTON_A));
  check_preview(true, false);
  assert(quick_input(VPAD_BUTTON_A, VPAD_BUTTON_A));
  check_preview(false, false);
  assert(quick_input(0, 0));
  PRESS(A);
  assert(quick_stop() == QUICK_DISCONNECT);

  quick_reset(false, false); // HUD disabled in the profile.
  open_panel();
  PRESS(X);
  check_preview(true, false);
  assert(quick_input(0, 0));
  check_preview(false, false);
  PRESS(X);
  quick_reset(true, true);
  assert(!quick_legacy_preview() && !quick_blocked() && !quick_prepare() && quick_hud_visible());
}

static void quit_and_disconnect(void) {
  quick_reset(false,true);
  open_panel();
  PRESS(UP);
  assert(quick_input(VPAD_BUTTON_A | VPAD_BUTTON_X, VPAD_BUTTON_A | VPAD_BUTTON_X));
  check_preview(true, true);
  assert(quick_input(0, 0));
  check_preview(false, true);
  PRESS(A);
  assert(quick_prepare() && confirm_label && !quit_label && !preview_label);
  PRESS(A);
  assert(quick_stop() == 0);
  PRESS(B);
  assert(quick_prepare() && quit_label && !confirm_label);
  PRESS(A);
  assert(quick_input(VPAD_BUTTON_X, 0) && quick_stop() == 0 && !quick_legacy_preview());
  assert(quick_prepare() && confirm_label);
  PRESS(X);
  assert(quick_stop() == 2 && !quick_prepare() && quick_blocked() && !quick_legacy_preview());
  assert(quick_input(0, 0) && quick_blocked() && quick_stop() == 2);

  quick_reset(true,true);
  assert(quick_hud_visible() && quick_volume() == 100 && quick_stop() == 0);
  open_panel();
  assert(!quit_label);
  PRESS(UP);
  PRESS(X);
  check_preview(true, true);
  assert(quick_input(0, 0));
  check_preview(false, true);
  assert(!quit_label);
  PRESS(A);
  assert(quick_stop() == 1 && quick_blocked() && !quick_prepare());
}

static void subscription_display(void) {
  quick_reset(false,false);
  open_panel();
  int before = canvases;
  assert(!waiting_label && !subscribed_label);
  atomic_store(&status, DSU_WAITING);
  assert(quick_prepare() && waiting_label && !subscribed_label && canvases == before + 1);
  assert(quick_prepare() && canvases == before + 1);
  atomic_store(&status, DSU_SUBSCRIBED);
  assert(quick_prepare() && !waiting_label && subscribed_label && canvases == before + 2);
  atomic_store(&status, DSU_WAITING);
  assert(quick_prepare() && waiting_label && !subscribed_label && canvases == before + 3);
  PRESS(UP);
  PRESS(A);
  assert(quick_prepare() && confirm_label && !waiting_label && !subscribed_label);
  atomic_store(&status, DSU_SUBSCRIBED);
  assert(quick_prepare() && canvases == before + 4);
  PRESS(B);
  assert(quick_prepare() && subscribed_label);
  atomic_store(&status, DSU_INACTIVE);
  assert(quick_prepare() && !waiting_label && !subscribed_label);
  PRESS(B);
  release_close();
}

static atomic_bool finished;

static void *input_worker(void *arg) {
  (void)arg;
  for (int i = 0; i < 1000; ++i) {
    atomic_store(&status, i%2 ? DSU_WAITING : DSU_SUBSCRIBED);
    assert(quick_input(COMBO, COMBO));
    assert(quick_input(0, 0));
    PRESS(DOWN);
    PRESS(A);
    PRESS(X);
    assert(quick_input(0, 0));
    PRESS(B);
    assert(quick_input(0, 0));
  }
  atomic_store(&finished, true);
  return NULL;
}

static void concurrent_render(void) {
  quick_reset(false,true);
  pthread_t worker;
  assert(!pthread_create(&worker, NULL, input_worker, NULL));
  do {
    assert(quick_volume() == 100 && quick_stop() == 0);
    (void)quick_hud_visible();
    (void)quick_blocked();
    struct quick_frame frame = quick_prepare_frame();
    assert(!frame.legacy || (!frame.hud && !frame.panel));
  } while (!atomic_load(&finished));
  assert(!pthread_join(worker, NULL));
  assert(!quick_prepare() && !quick_blocked() && quick_hud_visible());
}

int main(void) {
  quick_reset(false,true);
  assert(!quick_lab("unknown") && quick_lab("native"));
  assert(quick_prepare_frame().lab==1 && quick_prepare_frame().panel && canvases==1);
  assert(quick_lab("legacy") && quick_prepare_frame().legacy);
  quick_reset(false,true);
  assert(!quick_prepare_frame().lab);
  canvases=0;
  panel_controls();
  quick_reset(false,false);
  open_panel();
  PRESS(DOWN);
  PRESS(A);
  assert(!quick_hud_visible());
  color_preview();
  quit_and_disconnect();
  subscription_display();
  quick_reset(false,true);
  open_panel();
  PRESS(Y);
  assert(!restarts && quick_prepare());
  PRESS(L);
  assert(quick_prepare_frame().chroma==-1 && !quick_prepare() && !quick_hud_visible());
  assert(quick_input(0,0) && quick_prepare_frame().chroma==0);
  PRESS(R);
  assert(quick_prepare_frame().chroma==1 && !quick_prepare());
  assert(quick_input(VPAD_BUTTON_X,VPAD_BUTTON_X) && !quick_legacy_preview());
  assert(quick_input(0,0) && quick_prepare());
  PRESS(RIGHT);
  assert(quick_prepare() && !quick_hud_visible() && !quit_label);
  PRESS(X);assert(!quick_legacy_preview() && !quick_stop());
  PRESS(B);assert(quick_input(0,0) && quick_prepare() && quit_label);
  trial_time=TRIAL_WARMUP;
  assert(quick_prepare());
  int saved=canvases;
  ++trial_time;
  assert(quick_prepare() && canvases==saved+1);
  PRESS(Y);
  assert(restarts==1 && !quick_prepare());
  assert(quick_input(VPAD_BUTTON_Y,0) && !quick_stop());
  assert(quick_input(0,0) && !quick_blocked());
  open_panel();
  PRESS(UP); PRESS(A); PRESS(Y);
  assert(quick_prepare() && confirm_label && restarts==1);
  trial_time=TRIAL_OFF;
  concurrent_render();
  puts("Quick controls routing, actions, DSU subscription, redraw and cross-thread reads passed");
}
