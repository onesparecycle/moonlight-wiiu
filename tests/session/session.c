// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real session loop and menu. Simulate only platform and host APIs.
// This does not test the protocol, timing on hardware or actual controller traffic.
#include "connection.h"
#include "wiiu/menu.h"
#include "wiiu/ip_platform.h"
IpPlatformInput ip_platform_input(void) { return (IpPlatformInput){.fresh=true}; }
bool ip_platform_local(IpNetwork *net) { *net=(IpNetwork){0}; return false; }
#include "wiiu/steam.h"
#include "wiiu/quick.h"
#include "wiiu/wiiu.h"
#include "wiiu/metrics.h"
#include <SDL2/SDL.h>
#include <mbedtls/entropy.h>
#include <whb/gfx.h>
#include <vpad/input.h>
#include <errors.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int moonlight_main(int, char **);
void job_reset(void) {}
bool job_exiting(void) { return false; }
bool job_cancelled(void) { return false; }
int job_run(int (*fn)(void*), void *data, bool interrupt_stream) { return fn(data); }
int disable_gamepad, swap_buttons, wiiu_video_buffer_kib, wiiu_backlog_ms, wiiu_adaptive_poll;
mouse_modes mouse_mode;
wiiu_media_config_t media_config;
AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu;
DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu;
struct GS_CLIENT_T { int timeout; } client;

enum scenario {
  GRAPHICS_FAIL, CLIENT_FAIL, BUSY, PAIR_FAIL, PAIR_OK, STATUS_FAIL, MISSING,
  LAUNCH_FAIL, START_FAIL, INPUT_FAIL, EARLY_STOP, REMOTE_STOP, RELAY_FAIL,
  RELAY_BLOCKED, RELAY, VIEW, EXIT_ACTIVE, RECONNECT, STEAM_FAIL, STEAM_OK, STEAM_EXIT, HOST_AUDIO, BAD_PAIRING, QUICK_LEAVE, QUICK_END
};
static enum scenario test;
static const char *steps;
static int statuses, starts, draws, stops, opens, closes, paired, quits;
static bool home, metrics, streaming, worker, relay, shutdown_done;
static pthread_t owner;
static PCONNECTION_LISTENER_CALLBACKS listener;

static void *terminate(void *arg) {
  listener->connectionTerminated(*(int *)arg);
  return NULL;
}

// Schedule the callback on another thread at a deterministic point.
static void notify(int error) {
  pthread_t t;
  assert(!pthread_create(&t, NULL, terminate, &error));
  assert(!pthread_join(t, NULL));
}

void wiiu_proc_init(void) { home = true; }
void wiiu_proc_shutdown(void) {
  assert(home && !metrics && !streaming && !worker && !relay);
  shutdown_done = true;
}
void wiiu_proc_set_home_enabled(int enabled) {
  assert(home != !!enabled);
  home = enabled;
}

// One step per pass, uppercase letters are presses on the real menu.
// 't' expects the main loop to consume a pending termination before drawing.
int wiiu_proc_running(void) {
  if (!*steps) return 0;
  switch (*steps) {
    case 'z': assert(state == STATE_START_STEAM); break;
    case 'v': assert(state == STATE_STEAM); break;
    case 'c': assert(state == STATE_CONNECTING); break;
    case 's': assert(state == STATE_START_STREAM); break;
    case 'p': assert(state == STATE_PAIRING); break;
    case 'd': assert(state == STATE_STREAMING); break;
    case 't': assert(state == STATE_STOP_STREAM || state == STATE_STREAMING); break;
    case 'i': assert(state == STATE_INVALID); break;
    case '!':
      assert(state == STATE_DISCONNECTED && !metrics);
      notify(-777); // Detached callback after a failed start or a local stop.
      assert(state == STATE_DISCONNECTED && !strstr(message_buffer, "-777"));
      break;
    default:
      assert(state == STATE_DISCONNECTED || state == STATE_CONNECTED);
      return 1;
  }
  ++steps;
  return 1;
}
uint32_t wiiu_input_buttons_triggered(void) {
  switch (*steps++) {
    case 'Z': return VPAD_BUTTON_ZR;
    case 'A': return VPAD_BUTTON_A;
    case 'B': return VPAD_BUTTON_B;
    case 'Y': return VPAD_BUTTON_Y;
    case 'X': return VPAD_BUTTON_X;
    case 'R': return VPAD_BUTTON_R;
    case '!': case '.': return 0;
    default: assert(0);
  }
}

static int remembered;
static int pending_request;
void quick_reset(bool is_steam, bool overlay_enabled) { pending_request=0; }
int quick_stop(void) { return pending_request; }
static bool steam;
bool steam_begin(const CONFIGURATION *cfg) {
  assert(!steam && !streaming && !worker && !relay && !metrics && home);
  assert(!strcmp(cfg->address, "192.168.1.10"));
  return steam = test != STEAM_FAIL;
}
bool steam_tick(void) {
  assert(steam && !streaming);
  return test == STEAM_EXIT;
}
void steam_end(void) { assert(steam && !streaming); steam = false; }

GS_CLIENT gs_new(const char *dir) { return test == CLIENT_FAIL || test == BAD_PAIRING ? NULL : &client; }
int gs_conf_init(const char *dir) { return GS_FAILED; }
int gs_get_error(const char **msg) { return test == BAD_PAIRING ? GS_BAD_PAIRING_FILES : GS_FAILED; }
void gs_destroy(GS_CLIENT h) { assert(h == &client && !metrics && home); }
void gs_set_timeout(GS_CLIENT h, int seconds) { h->timeout = seconds; }
int gs_pair(GS_CLIENT h, PSERVER_DATA s, const char *pin) {
  assert(!s->currentGame && h->timeout == 60 && strlen(pin) == 4);
  paired++;
  s->paired = test == PAIR_OK;
  return s->paired ? GS_OK : GS_FAILED;
}
int gs_get_status(GS_CLIENT h, PSERVER_DATA s, const char *address, bool unsupported) {
  assert(!s->modes && !s->hostname && !s->currentGame && !s->serverInfo.rtspSessionUrl);
  statuses++;
  s->serverInfo.address = address;
  s->hostname = strdup("mock");
  s->mac = strdup("02:00:00:00:00:01");
  s->modes = calloc(1, sizeof(*s->modes));
  s->paired = test != BUSY && test != PAIR_OK && test != PAIR_FAIL;
  if (test == BUSY || (test == RECONNECT && statuses == 2)) s->currentGame = 42;
  return test == STATUS_FAIL && statuses == 1 ? GS_IO_ERROR : GS_OK;
}
int gs_applist(GS_CLIENT h, const SERVER_DATA *s, PAPP_LIST *list) {
  assert(!s->currentGame && s->paired);
  *list = calloc(1, sizeof(**list));
  (*list)->name = strdup(test == MISSING ? "Different" : "Desktop");
  (*list)->id = 17;
  return GS_OK;
}
int gs_start_app(GS_CLIENT h, PSERVER_DATA s, PSTREAM_CONFIGURATION c, int id,
                 bool gfe, bool sops, bool audio, int mask) {
  assert(metrics && !worker && c->supportedVideoFormats == VIDEO_FORMAT_H264);
  assert(audio == (test == HOST_AUDIO));
  assert(id == (s->currentGame ? 42 : 17));
  assert(mask == (media_config.viewonly ? 0 : 7));
  if (test == LAUNCH_FAIL) return GS_FAILED;
  s->currentGame = id;
  s->serverInfo.rtspSessionUrl = strdup("mock");
  return GS_OK;
}
int gs_quit_app(GS_CLIENT h, PSERVER_DATA s) {
  assert(!streaming && !worker && !metrics);
  quits++;
  return GS_OK;
}
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION c) { memset(c, 0, sizeof(*c)); }
int LiStartConnection(PSERVER_INFORMATION s, PSTREAM_CONFIGURATION c,
    PCONNECTION_LISTENER_CALLBACKS cb, PDECODER_RENDERER_CALLBACKS video,
    PAUDIO_RENDERER_CALLBACKS audio, void *ctx, int flags, void *actx, int aflags) {
  assert(!streaming && metrics && home);
  assert(video == &decoder_callbacks_wiiu && audio == &audio_callbacks_wiiu);
  starts++;
  listener = cb;
  if (test == START_FAIL) return -23; // common-c unwinds internally on error.
  streaming = true;
  cb->connectionStarted();
  if (test == EARLY_STOP) notify(ML_ERROR_NO_VIDEO_FRAME);
  return 0;
}
void LiStopConnection(void) {
  assert(streaming && !worker && !relay && metrics);
  streaming = false;
  stops++;
}
void wiiu_stream_draw(void) {
  assert(streaming && worker && !home && metrics && test != EARLY_STOP);
  draws++;
  if (test == REMOTE_STOP) notify(ML_ERROR_GRACEFUL_TERMINATION);
  else if (test == QUICK_LEAVE) pending_request=QUICK_DISCONNECT;
  else if (test == QUICK_END) pending_request=QUICK_QUIT;
  else if (test != EXIT_ACTIVE) state = STATE_STOP_STREAM; // Local shortcut.
}

void wiiu_media_options(unsigned poll, unsigned samples, unsigned queue, bool pad,
                         bool latest, bool passive, bool rumble) {
  assert(!metrics && !worker && !relay);
  media_config.viewonly = passive;
  media_config.rumble = rumble;
  assert(rumble == !passive);
}
uint32_t wiiu_input_num_controllers(void) { assert(!media_config.viewonly); return 3; }
bool wiiu_start_dsu(const char *host, bool motion) {
  assert(metrics && !relay && !worker && media_config.viewonly && motion);
  assert(!strcmp(host, "192.168.1.10"));
  opens++;
  relay = test != RELAY_FAIL;
  return relay;
}
void wiiu_stop_dsu(void) {
  assert(!worker && metrics);
  if (relay) closes++;
  relay = false;
}
void start_input_thread(void) {
  assert(streaming && !home && !worker && test != EARLY_STOP);
  if (test == INPUT_FAIL) state = STATE_STOP_STREAM;
  else worker = true;
}
void stop_input_thread(void) { assert(streaming); worker = false; }
void metrics_start(int overlay, int logs, int w, int h, int fps, int bitrate, int packet) {
  assert(!metrics && !worker && !relay);
  metrics = true;
}
void metrics_stop(void) { assert(metrics && !worker && !streaming && !relay); metrics = false; }
void metrics_event(const char *event, int value) { assert(metrics && pthread_equal(owner, pthread_self())); }

void mbedtls_entropy_init(mbedtls_entropy_context *ctx) {}
void mbedtls_entropy_free(mbedtls_entropy_context *ctx) {}
int mbedtls_entropy_func(void *ctx, unsigned char *data, size_t n) { memset(data, 0, n); return 0; }
int WHBGfxInit(void) { return test != GRAPHICS_FAIL; }
void WHBGfxShutdown(void) {}
int SDL_InitSubSystem(unsigned flags) { return 0; }
void SDL_QuitSubSystem(unsigned flags) {}
void wiiu_setup_renderstate(void) { assert(test != GRAPHICS_FAIL); }
void wiiu_stream_init(uint32_t w, uint32_t h) {}
void wiiu_stream_fini(void) {}
void wiiu_net_init(void) {}
void wiiu_net_shutdown(void) {}
void wiiu_input_init(void) {}
void wiiu_rumble(unsigned short n, unsigned short low, unsigned short high) {}
void Font_Init(void) {}
void Font_Deinit(void) {}
void Font_Draw_TVDRC(void) {}
void Font_BeginCanvas(void) {}
void Font_EndCanvas(void) {}
void Font_Box(int x, int y, int w, int h, int r, uint32_t color) {}
int Font_TextWidth(int size, const char *text) { return (int)strlen(text) * size / 2; }
size_t Font_Fit(int size, int width, const char *text) { return strlen(text); }
void Font_Label(int x, int y, int size, int width, uint32_t color, const char *text) {}

#define DSU "dsu=true\ndsu_motion=true\n"
static void run(enum scenario which, const char *script, const char *options, int end) {
  FILE *fp = fopen("moonlight-ng.conf", "w");
  assert(fp);
  if (*options == '[') fputs(options,fp);
  else fprintf(fp, "address=192.168.1.10\nautostream=true\nrumble=true\n%s", options);
  assert(!fclose(fp));
  state = STATE_INVALID;
  is_error = message_buffer[0] = 0;
  remembered = 0;
  statuses = starts = draws = stops = opens = closes = paired = quits = 0;
  shutdown_done = false;
  test = which;
  steps = script;
  assert(moonlight_main(0, NULL) == (test == GRAPHICS_FAIL));
  assert(shutdown_done && !*steps && state == end);
  assert(stops == starts - (test == START_FAIL));
  assert(closes == opens - (test == RELAY_FAIL));
}

int main(void) {
  owner = pthread_self();
  run(GRAPHICS_FAIL, "", "", STATE_INVALID);
  run(CLIENT_FAIL, "i", "", STATE_INVALID);
  run(BAD_PAIRING, "i", "", STATE_INVALID);
  run(HOST_AUDIO, "csdt", "localaudio=yes\n", STATE_DISCONNECTED);
  assert(draws == 1 && remembered == 1);
  run(BUSY, "cAp", "", STATE_DISCONNECTED);
  assert(!paired && is_error);
  run(PAIR_FAIL, "cAp", "", STATE_CONNECTED);
  assert(paired == 1 && client.timeout == 5 && is_error);
  run(PAIR_OK, "cApAsdt", "", STATE_DISCONNECTED);
  assert(paired == 1 && client.timeout == 5 && draws == 1);
  run(STATUS_FAIL, "cAc.", "", STATE_CONNECTED);
  assert(statuses == 2 && remembered == 1 && !starts);
  run(MISSING, "cs", DSU, STATE_CONNECTED);
  assert(is_error && !starts && closes == 1);
  run(LAUNCH_FAIL, "cs", DSU, STATE_CONNECTED);
  assert(is_error && !starts && closes == 1);
  run(START_FAIL, "cs!Ac.", DSU, STATE_CONNECTED);
  assert(starts == 1 && closes == 1 && statuses == 2);
  run(HOST_AUDIO, "c.", "address=invalid...host\n", STATE_CONNECTED);
  assert(!starts);
  run(INPUT_FAIL, "cst", DSU "quitappafter=true\n", STATE_DISCONNECTED);
  assert(!quits);
  assert(is_error && !draws && closes == 1);
  run(EARLY_STOP, "cst", DSU, STATE_DISCONNECTED);
  assert(is_error && strstr(message_buffer, "video") && !draws);
  run(REMOTE_STOP, "csdt", "quitappafter=true\n", STATE_DISCONNECTED);
  assert(quits == 0);
  assert(!is_error && strstr(message_buffer, "host"));
  run(RELAY_FAIL, "cs", DSU, STATE_CONNECTED);
  assert(is_error && opens == 1 && !starts);
  run(RELAY_BLOCKED, "cs", DSU "remote=yes\n", STATE_CONNECTED);
  assert(is_error && !opens && !starts);
  run(RELAY_BLOCKED, "cs", DSU "disable_gamepad=true\n", STATE_CONNECTED);
  assert(is_error && !opens && !starts);
  run(RELAY, "csdt", DSU "quitappafter=true\n", STATE_DISCONNECTED);
  assert(opens == 1 && closes == 1 && quits == 1);
  run(VIEW, "csdt", DSU "viewonly=true\n", STATE_DISCONNECTED);
  assert(media_config.viewonly && !opens && !quits);
  run(EXIT_ACTIVE, "csd", DSU, STATE_STREAMING);
  assert(draws == 1 && closes == 1);
  run(RECONNECT, "csdt!YRBAc.Asdt", "", STATE_DISCONNECTED);
  assert(draws == 2 && stops == 2 && statuses == 2);
  run(STEAM_FAIL, "cZzAc.", "autostream=false\n", STATE_CONNECTED);
  assert(!steam && !starts && statuses == 2);
  run(STEAM_OK, "cZzvtZzvt", "autostream=false\n", STATE_DISCONNECTED);
  assert(!steam && !starts && !quits);
  run(STEAM_EXIT, "cZzv", "autostream=false\n", STATE_STEAM);
  assert(!steam && !starts);
  #define PC "[general]\ndefault_host=desk\n[host.desk]\nname=Test PC\naddress=192.168.1.10\nprotocol=steam\n"
  run(STEAM_OK, "Azvt", PC "autostream=no\n", STATE_DISCONNECTED);
  assert(!statuses && !starts && !quits);
  run(STEAM_OK, "zvt", PC "autostream=true\n", STATE_DISCONNECTED);
  assert(!statuses && !starts && !quits);
  run(STEAM_OK, ".", PC "autostream=true\nbadkey=oops\n", STATE_DISCONNECTED);
  assert(!statuses && !starts);
  run(QUICK_LEAVE, "csdt", "quitappafter=true\n", STATE_DISCONNECTED);
  assert(!quits);
  run(QUICK_END, "csdt", "quitappafter=false\n", STATE_DISCONNECTED);
  assert(quits==1);
  puts("Session lifecycle OK");
}

bool menu_touch_take(int *x, int *y) { (void)x; (void)y; return false; }

void artwork_clear(void) {}
void artwork_load_page(PAPP_LIST list, int first) { (void)list; (void)first; }
const uint8_t *artwork_get(int slot) { (void)slot; return NULL; }
void Font_Image(int x,int y,int w,int h,const uint8_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }

#include "../../src/wiiu/wake.h"
bool wake_remember(const char *address,const char *mac) { assert(address && mac); remembered++; return true; }
WakeResult wake_send(const char *address) { (void)address; return WAKE_UNKNOWN; }
