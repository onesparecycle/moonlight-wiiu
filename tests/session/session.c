// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real session loop and menu. Simulate only platform and host APIs.
// This does not test the protocol, timing on hardware or actual controller traffic.
#include "connection.h"
#include "wiiu/menu.h"
#include "wiiu/ip_platform.h"
#include "wiiu/bonjour.h"
#include "wiiu/host_key.h"
#include "wiiu/pair_history.h"
#include "wiiu/steam.h"
#include "wiiu/quick.h"
#include "wiiu/wiiu.h"
#include "wiiu/metrics.h"
#include "wiiu/trial.h"
static TrialResult fake_result;
const TrialResult *metrics_last_trial(void) {return &fake_result;}
uint64_t metrics_us(void) {return 80000000;}
int metrics_trial_progress(void) {return TRIAL_TOTAL;}
#include <SDL2/SDL.h>
#include <mbedtls/entropy.h>
#include <whb/gfx.h>
#include <vpad/input.h>
#include <errors.h>
#include <assert.h>
#include "wiiu/decoder_lab.h"
DecoderLab bench;
const DecoderCase bench_cases[]={{"test",854,480,60,0,0}};
void bench_start(unsigned depth) { (void)depth; assert(0); }
void bench_stop(void) { bench.running=false; }
void bench_tick(void) { assert(0); }
#include <stdlib.h>
#include <string.h>

extern int autostream;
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
  TUNE_OK, TUNE_CANCEL, TUNE_ID, TUNE_RENAME, TUNE_INCOMPLETE,
  LIVE_PLAY, LIVE_CYCLE, LIVE_WRONG_HOST,
  SAFE_BOOT, NO_IP, NO_SOCKET, LOCAL_ONLY, GRAPHICS_FAIL, CLIENT_FAIL, BUSY, PAIR_FAIL, PAIR_OK, STATUS_FAIL, MISSING,
  LAUNCH_FAIL, START_FAIL, INPUT_FAIL, EARLY_STOP, REMOTE_STOP, RELAY_FAIL,
  RELAY_BLOCKED, RELAY, VIEW, EXIT_ACTIVE, RECONNECT, STEAM_FAIL, STEAM_OK, STEAM_EXIT, HOST_AUDIO, BAD_PAIRING, QUICK_LEAVE, QUICK_END,
  LIB_PLAY, LIB_RENAME, LIB_MISMATCH, LIB_UNPAIRED, LIB_BUSY, LIB_CANCEL, LIB_RESUME,
  SHELF_RETURN, SHELF_BACK, SHELF_RESUME, SHELF_BUSY, SHELF_RENAMED, SHELF_NEW_ID, SHELF_DUPLICATE,
  SHELF_LIST_FAIL, SHELF_STATUS_FAIL, SHELF_UNPAIRED, SHELF_DSU_FAIL, SHELF_LAUNCH_FAIL, SHELF_BLOCKED,
  LOCAL_RELAY, LOCAL_RENEW, LOCAL_CANCEL, LOCAL_PREEMPT, LOCAL_TIMEOUT, LOCAL_ERROR, LOCAL_EXIT,
  LOCAL_SHELF,
  BROWSE_SELECT, BROWSE_RENEW, BROWSE_EXIT, BROWSE_BACK, BROWSE_CUSTOM,
  BROWSE_REFRESH, BROWSE_OFF, PLAIN_DNS
};
static enum scenario test;
static const char *steps;
static int statuses, starts, draws, stops, opens, closes, paired, quits;
static int lists, launches, sessions;
static bool shelf_test(void) {
  return (test >= SHELF_RETURN && test <= SHELF_BLOCKED) || test == LOCAL_SHELF;
}
static bool home, metrics, playback_ended, streaming, worker, relay, shutdown_done;
static pthread_t owner;
static PCONNECTION_LISTENER_CALLBACKS listener;

// Keep the real main loop and menus. Supply simulated DNS-SD results at
// the socket boundary and make leaks into streaming immediately visible.
#define LOGICAL "Desk.LoCaL."
#define DISCOVERED "studio.local"
#define NUMERIC "192.168.1.10"
static uint32_t clock_ms;
#include "wiiu/live.h"
#include "wiiu/live_worker.h"
static bool monitoring,got_stream;
uint64_t LiGetMillis(void) {return clock_ms;}
bool live_active(void) {return monitoring;}
static const char *remote;
bool live_control(void) {return monitoring && test!=LIVE_PLAY;}
bool live_qa(void) {return live_control();}
void metrics_restart_trial(void) {assert(0);}
bool live_push_allowed(void) {return false;}
void live_allow_push(bool allow) {assert(!allow);}
bool live_worker_start(uint32_t now) {return monitoring;}
void live_worker_stop(void) {}
void live_worker_step(uint32_t now,const char *json,bool (*action)(const char *),bool pressure)
{
  live_tick(now,json,action);
}
const char *live_code(void) {return "fixture";}
bool live_open(const uint8_t ip[4],const uint8_t mask[4],int control,uint32_t now)
{
  assert(!monitoring && ((test==LIVE_PLAY && !control) ||
      ((test==LIVE_CYCLE || test==LIVE_WRONG_HOST) && control==2)));
  return monitoring=true;
}
void Font_Draw_DRConly(void) {assert(monitoring);}
void live_close(void) {monitoring=false;}
LiveWindow metrics_window(void) {return (LiveWindow){.fps=60,.window=1};}
void live_tick(uint32_t now,const char *json,bool (*action)(const char *))
{
  assert(monitoring && json && !strstr(json,"fixture") && !strstr(json,NUMERIC));
  if (remote) {
    if (!strcmp(remote,"results")) assert(strstr(json,"\"run\":3") && strstr(json,"\"pass\":1"));
    assert(action(remote));
    remote=NULL;
  }
  if (strstr(json,"\"screen\":\"stream\"")) {
    assert(streaming && worker && !action("lab") && strstr(json,"\"fps\":60"));
    got_stream=true;
    if (live_qa()) {
      assert(strstr(json,"\"owned\":1") && action("stop"));
    }
  }
}
static int searches, resolutions, search_closes;
static Bonjour *active_search;
static const char *endpoint;

IpPlatformInput ip_platform_input(void) {
  return (IpPlatformInput){.fresh=true, .ms=clock_ms};
}
bool ip_platform_local(IpNetwork *net) {
  *net = (IpNetwork){{192,168,1,29},{255,255,255,0}};
  return true;
}

void bonjour_close(Bonjour *b) {
  if (!b || !b->active) return;
  assert(b == active_search);
  active_search = NULL;
  b->active = false;
  ++search_closes;
}

bool bonjour_open(Bonjour *b,const IpNetwork *net,const char *target,uint32_t now) {
  assert(b && !streaming && !worker);
  bonjour_close(b); // Reuse of the same handle implicitly closes the old search.
  assert(!active_search);
  assert(net && net->local[3]==29 && net->mask[2]==255);
  memset(b,0,sizeof *b);
  assert(mdns_start(&b->model,target,42));
  if (target) {
    assert(host_same(target,test==BROWSE_RENEW ? DISCOVERED : LOGICAL));
    ++resolutions;
  } else {
    assert(test>=BROWSE_SELECT && test<=BROWSE_REFRESH);
    ++searches;
  }
  if (test==LOCAL_ERROR) { b->failed=true; return false; }
  active_search=b;
  b->started_ms=now;
  b->active=true;
  return true;
}

bool bonjour_poll(Bonjour *b,uint32_t now) {
  if (!b->active) return false;
  assert(b==active_search && !streaming && !worker);
  if (now-b->started_ms>=2500) { bonjour_close(b); return true; }
  if (test==LOCAL_CANCEL || test==LOCAL_TIMEOUT || test==LOCAL_EXIT || b->count) return false;
  bool lookup=b->model.target[0]!=0;
  MdnsHost *host=&b->hosts[0];
  strcpy(host->host,lookup && test!=BROWSE_RENEW ? "desk.local" : DISCOVERED);
  if (!lookup) {
    strcpy(host->name,"Studio PC");
    host->port=test==BROWSE_CUSTOM ? 48123 : 47989;
  }
  endpoint=lookup ? (resolutions==1 ? "192.168.1.40" : "192.168.1.98") : "192.168.1.72";
  assert(ip_parse(endpoint,host->ip));
  b->count=1;
  if (test==LOCAL_RELAY) {
    // Two NICs announced in an arbitrary order. Selection is deterministic.
    b->hosts[1]=*host;
    host->ip[3]=200;
    b->count=2;
  }
  return true; // Remain open like the transport until the UI closes the search.
}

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

static int mock_hbl;
int wiiu_proc_uses_hbl_return(void) { return mock_hbl; }
void wiiu_proc_init(void) { home = true; }
void wiiu_proc_shutdown(void) {
  assert(home && !metrics && !streaming && !worker && !relay);
  assert(!active_search);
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
  clock_ms += test==LOCAL_TIMEOUT && state==STATE_RESOLVING ? 2500 : 16;
  switch (*steps) {
    case 'r': case 'b':
      assert(state==STATE_RESOLVING);
      return 1; // The resolver must continue polling controls on every frame.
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
      if (test==BROWSE_BACK && !steps[1]) assert(!active_search);
      return 1;
  }
  ++steps;
  return 1;
}
uint32_t wiiu_input_buttons_triggered(void) {
  switch (*steps++) {
    case '1': remote="smooth";clock_ms+=70;return 0;
    case '2': remote="response";clock_ms+=70;return 0;
    case '3': remote="quality";clock_ms+=70;return 0;
    case '4': remote="start";clock_ms+=70;return 0;
    case '5': remote="results";clock_ms+=70;return 0;
    case '6': remote="restore";clock_ms+=70;return 0;
    case 'r': return 0;
    case 'b': return VPAD_BUTTON_B;
    case 'G': return VPAD_BUTTON_STICK_L;
    case 'Z': return VPAD_BUTTON_ZR;
    case 'A': return VPAD_BUTTON_A;
    case 'B': return VPAD_BUTTON_B;
    case 'Y': return VPAD_BUTTON_Y;
    case 'D': return VPAD_BUTTON_DOWN;
    case 'U': return VPAD_BUTTON_UP;
    case 'X': return VPAD_BUTTON_X;
    case 'R': return VPAD_BUTTON_R;
    case '<': return VPAD_BUTTON_LEFT;
    case '>': return VPAD_BUTTON_RIGHT;
    case '+': return VPAD_BUTTON_PLUS;
    case '!': case '.': return 0;
    default: assert(0);
  }
}

static int remembered;
static int pending_request;
bool quick_lab(const char *action) { return !strcmp(action,"normal"); }
void quick_set_lookup(const char *(*lookup)(const char *)) { (void)lookup; }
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
  assert(!active_search && endpoint && !strcmp(address,endpoint));
  statuses++;
  s->serverInfo.address = address;
  s->hostname = strdup("mock");
  if (test==LIVE_CYCLE || test==LIVE_WRONG_HOST)
    s->uuid=strdup(test==LIVE_WRONG_HOST && statuses==2 ? "another" : "dashboard");
  if (test<=TUNE_INCOMPLETE)
    s->uuid=strdup(test==TUNE_ID && statuses==2 ? "another" : "dashboard");
  if (test>=LIB_PLAY && test<=LIB_RESUME) {
    s->uuid=strdup(test==LIB_MISMATCH && statuses==2 ? "another" : "dashboard");
    if (test==LIB_BUSY && statuses==2) s->currentGame=808;
    if (test==LIB_RESUME && statuses==2) s->currentGame=17;
  }
  s->mac = strdup("02:00:00:00:00:01");
  s->modes = calloc(1, sizeof(*s->modes));
  s->paired = test != BUSY && test != PAIR_OK && test != PAIR_FAIL;
  if (test == BUSY || (test == RECONNECT && statuses == 2)) s->currentGame = 42;
  if (test == SHELF_RESUME) s->currentGame = 87;
  // The host can change after the shelf has opened, before we press Play.
  if (statuses == 2) {
    if (test == LIB_UNPAIRED) s->paired = false;
    if (test == SHELF_BUSY) s->currentGame = 17;
    if (test == SHELF_UNPAIRED) s->paired = false;
    if (test == SHELF_STATUS_FAIL) return GS_IO_ERROR;
  }
  return test == STATUS_FAIL && statuses == 1 ? GS_IO_ERROR : GS_OK;
}
int gs_applist(GS_CLIENT h, const SERVER_DATA *s, PAPP_LIST *list) {
  assert((!s->currentGame || shelf_test() || test==LIB_RESUME) && s->paired);
  ++lists;
  if (test == SHELF_LIST_FAIL && lists == 2) return GS_IO_ERROR;
  *list = calloc(1, sizeof(**list));
  (*list)->name = strdup((test==TUNE_RENAME && lists==2) || test == MISSING || (test==LIB_RENAME && lists==1) ? "Different" : "Desktop");
  (*list)->id = 17;
  if (shelf_test()) {
    // Desktop comes first. The shelf must use the prefixed app's actual id.
    PAPP_LIST game = (*list)->next = calloc(1, sizeof(*game));
    game->name = strdup(test == SHELF_RENAMED && lists == 2 ? "Switch - River" : "Switch - Lake");
    game->id = test == SHELF_NEW_ID && lists == 2 ? 89 : 87;
    if (test == SHELF_DUPLICATE && lists == 2) (*list)->id = game->id;
  }
  return GS_OK;
}
int gs_start_app(GS_CLIENT h, PSERVER_DATA s, PSTREAM_CONFIGURATION c, int id,
                 bool gfe, bool sops, bool audio, int mask) {
  assert(metrics && !worker && c->supportedVideoFormats == VIDEO_FORMAT_H264);
  assert(audio == (test == HOST_AUDIO));
  ++launches;
  if (shelf_test()) {
    if (test == SHELF_BACK || (test == SHELF_RETURN && launches == 2)) {
      assert(id == 17 && !relay && mask == 7 && media_config.rumble);
    } else {
      assert(statuses == 2 && lists == 2 && id == 87);
      assert(s->currentGame == (test == SHELF_RESUME ? id : 0));
      assert(relay && !mask && !media_config.rumble);
    }
  } else if (test==LIB_RESUME) assert(id==17 && s->currentGame==id);
  else assert(id == (s->currentGame ? 42 : 17));
  assert(mask == (media_config.viewonly ? 0 : 7));
  if (test == LAUNCH_FAIL || test == SHELF_LAUNCH_FAIL) return GS_FAILED;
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
  assert(!active_search && endpoint && !strcmp(s->address,endpoint));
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
  if (test==LIVE_CYCLE) {clock_ms+=70;return;}
  if (test<=TUNE_INCOMPLETE && test!=TUNE_CANCEL) return;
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
  assert(metrics && !relay && !worker && media_config.viewonly);
  if (shelf_test()) assert(statuses == 2 && lists == 2 && motion == (test == LOCAL_SHELF));
  else assert(motion);
  assert(!active_search && endpoint && !strcmp(host,endpoint));
  opens++;
  relay = test != RELAY_FAIL && test != SHELF_DSU_FAIL;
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
void stop_input_thread(void) { assert(streaming && playback_ended); worker = false; }
void metrics_start(int overlay, int logs, int w, int h, int fps, int bitrate, int packet) {
  assert(!metrics && !worker && !relay);
  playback_ended = false;
  if (test<=TUNE_INCOMPLETE || test==LIVE_CYCLE) {
    const int rates[]={3000,3500,5000};
    assert(!logs && overlay==2 && w==854 && h==480 && fps==60 && starts<3 && bitrate==rates[starts]);
    fake_result=(TrialResult){.width=w,.height=h,.fps=fps,.bitrate=bitrate,
        .frames=3599,.duration_us=test==TUNE_INCOMPLETE ? 0 : TRIAL_US,.audio_blocks=100,
        .have_audio_queue=true,.have_display_queue=true,.p99_us=19000,.p95_us=17200,.worst_us=20000};
  }
  metrics = true;
}
void metrics_end_playback(void) {
  assert(metrics && streaming && !playback_ended && pthread_equal(owner, pthread_self()));
  playback_ended = true;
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
static bool saw_network_stage;
void wiiu_net_init(void) { assert(saw_network_stage); }
enum wiiu_link wiiu_link_check(void) {
  return test == NO_IP ? LINK_NO_IP : test == NO_SOCKET ? LINK_NO_SOCKET :
         test == LOCAL_ONLY ? LINK_LOCAL_ONLY : LINK_OK;
}
void wiiu_net_shutdown(void) { assert(!active_search); }
void wiiu_input_init(void) {}
bool wiiu_boot_recovery(void) { return test==SAFE_BOOT; }
void wiiu_rumble(unsigned short n, unsigned short low, unsigned short high) {}
void Font_Init(void) {}
void Font_Deinit(void) {}
void Font_Draw_TVDRC(void) {}
void Font_BeginCanvas(void) {}
void Font_EndCanvas(void) {}
void Font_Box(int x, int y, int w, int h, int r, uint32_t color) {}
int Font_TextWidth(int size, const char *text) { return (int)strlen(text) * size / 2; }
size_t Font_Fit(int size, int width, const char *text) { return strlen(text); }
void Font_Label(int x, int y, int size, int width, uint32_t color, const char *text) {
  if (!strcmp(text, "Starting the Wii U network")) saw_network_stage = true;
}

#define DSU "dsu=true\ndsu_motion=true\n"
static void run(enum scenario which, const char *script, const char *options, int end) {
  if (options) {
    FILE *fp = fopen("warpu.conf", "w");
    assert(fp);
    if (*options == '[' || which>=LOCAL_RELAY) fputs(options,fp);
    else fprintf(fp,"address=" NUMERIC "\nautostream=true\nrumble=true\n%s",options);
    assert(!fclose(fp));
  } else {
    remove("warpu.conf"); // Actual first run with no pre-existing profile.
  }
  assert(!active_search);
  clock_ms=0;
  searches=resolutions=search_closes=0;
  endpoint=which==PLAIN_DNS ? "host.example" : which>=LOCAL_RELAY ? NULL : NUMERIC;
  state = STATE_INVALID;
  is_error = message_buffer[0] = 0;
  remembered = 0;
  statuses = starts = draws = stops = opens = closes = paired = quits = 0;
  lists = launches = 0;
  saw_network_stage = false;
  shutdown_done = false;
  test = which;
  steps = script;
  assert(moonlight_main(0, NULL) == (test == GRAPHICS_FAIL));
  assert(shutdown_done && !*steps && state == end);
  assert(!active_search && search_closes==searches+resolutions-(test==LOCAL_ERROR));
  if (which<LOCAL_RELAY || which==PLAIN_DNS) assert(!searches && !resolutions);
  assert(stops == starts - (test == START_FAIL));
  assert(closes == opens - (test == RELAY_FAIL || test == SHELF_DSU_FAIL));
  ++sessions;
}

static void switch_sessions(void) {
  // Never save one-off shelf overrides into the active Desktop profile.
  const char baseline[] = "[general]\ndefault_host=desk\nautostream=false\nrumble=true\n"
                          "[host.desk]\naddress=" NUMERIC "\napp=Desktop\ndsu=false\n";
  run(SHELF_RETURN, "c>AsdtAcAsdt", baseline, STATE_DISCONNECTED);
  assert(statuses == 3 && starts == 2 && opens == 1 && closes == 1 && !quits);
  FILE *fp = fopen("warpu.conf", "rb");
  char data[sizeof baseline];
  assert(fp && fread(data,1,sizeof data,fp) == sizeof baseline - 1);
  assert(!memcmp(data,baseline,sizeof baseline - 1) && !fclose(fp));
  run(SHELF_BACK, "c>BAsdt", baseline, STATE_DISCONNECTED);
  assert(statuses == 1 && starts == 1 && !opens && !quits);
  // The host's usual auto-quit preference must not end the resumed game.
  run(SHELF_RESUME, "c>Asdt", "autostream=false\nquitappafter=true\n", STATE_DISCONNECTED);
  assert(opens == 1 && closes == 1 && starts == 1 && !quits);
  // The explicit motion toggle survives launch revalidation and the resolved
  // IPv4 endpoint remains valid without a second mDNS query.
  run(LOCAL_SHELF, "cr>+Asdt", "address=" LOGICAL "\nautostream=false\nrumble=true\n", STATE_DISCONNECTED);
  assert(resolutions == 1 && statuses == 2 && opens == 1 && starts == 1);

  // Fail closed on loss of pairing, competing sessions or a stale app list.
  const enum scenario changed[] = {
    SHELF_BUSY, SHELF_RENAMED, SHELF_NEW_ID, SHELF_DUPLICATE, SHELF_LIST_FAIL, SHELF_UNPAIRED, SHELF_STATUS_FAIL
  };
  for (size_t i = 0; i < sizeof changed / sizeof *changed; i++) {
    run(changed[i], "c>As", baseline, changed[i] == SHELF_STATUS_FAIL ? STATE_DISCONNECTED : STATE_CONNECTED);
    assert(is_error && statuses == 2 && !opens && !launches && !starts && !quits);
  }
  run(SHELF_DSU_FAIL, "c>As", baseline, STATE_CONNECTED);
  assert(is_error && opens == 1 && !launches && !starts && !quits);
  run(SHELF_LAUNCH_FAIL, "c>As", baseline, STATE_CONNECTED);
  assert(is_error && opens == 1 && closes == 1 && launches == 1 && !starts && !quits);

  const char *blocked[] = {
    "autostream=false\nviewonly=true\n",
    "autostream=false\nremote=yes\n",
    "autostream=false\ndisable_gamepad=true\n"
  };
  for (size_t i = 0; i < sizeof blocked / sizeof *blocked; i++) {
    run(SHELF_BLOCKED, "c>A", blocked[i], STATE_CONNECTED);
    assert(statuses == 1 && lists == 1 && !opens && !launches && !starts);
  }
}

int main(void) {
  owner = pthread_self();
  run(TUNE_OK,"c<+AXcsdtcsdtcsdtA","autostream=false\nquitappafter=true\n",STATE_DISCONNECTED);
  assert(starts==3 && !quits && !menu_tuning() && lists==3);
  run(TUNE_CANCEL,"c<+AXcsdtB","autostream=false\nquitappafter=true\n",STATE_DISCONNECTED);
  assert(starts==1 && !quits && !menu_tuning());
  run(TUNE_ID,"c<+AXcB","autostream=false\n",STATE_DISCONNECTED);
  assert(!starts && !quits && !menu_tuning());
  run(TUNE_RENAME,"c<+AXcsdtcsB","autostream=false\n",STATE_DISCONNECTED);
  assert(starts==1 && !quits && !menu_tuning());
  run(TUNE_INCOMPLETE,"c<+AXcsdtB","autostream=false\n",STATE_DISCONNECTED);
  assert(starts==1 && !quits && !menu_tuning());
  run(LIVE_CYCLE,"cDZ<XABB14csdt24csdt34csdt56","autostream=false\nquitappafter=true\n",STATE_DISCONNECTED);
  assert(starts==3 && !quits && !menu_tuning() && !monitoring && !remote && lists==3);
  run(LIVE_WRONG_HOST,"cDZ<XABB14c","autostream=false\n",STATE_DISCONNECTED);
  assert(!starts && !quits && !menu_tuning() && !monitoring && !remote && !lists);
  got_stream=false;
  run(LIVE_PLAY,"cDZXBBAsdt","autostream=false\n",STATE_DISCONNECTED);
  assert(starts==1 && got_stream && !monitoring);
  run(SAFE_BOOT, "B.", "audio_ax=true\n", STATE_DISCONNECTED);
  assert(!searches && !statuses && !starts && !autostream);
  run(NO_IP, ".", NULL, STATE_DISCONNECTED);
  assert(!searches && !statuses && is_error && strstr(message_buffer, "address"));
  run(NO_SOCKET, ".", "", STATE_DISCONNECTED);
  assert(!searches && !statuses && is_error && strstr(message_buffer, "Aroma"));
  mock_hbl=1;
  run(NO_SOCKET, ".", "", STATE_DISCONNECTED);
  assert(!searches && !statuses && is_error && strstr(message_buffer, "Mii Maker"));
  assert(!strstr(message_buffer, "Aroma"));
  mock_hbl=0;
  run(LOCAL_ONLY, ".", "", STATE_DISCONNECTED);
  assert(!starts && !statuses && is_error && strstr(message_buffer, "169.254"));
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
  // Direct .local names use a session-owned IPv4 endpoint for status,
  // connection and DSU. Wake retains the stable DNS spelling from the file.
  #define LOCAL "address=" LOGICAL "\nrumble=true\n"
  run(LOCAL_RELAY, "crsdt", LOCAL "autostream=true\n" DSU, STATE_DISCONNECTED);
  assert(resolutions==1 && statuses==1 && remembered==1 && opens==1 && closes==1);
  assert(pair_history_seen("desk.local"));
  run(LOCAL_RENEW, "crBAcrAsdt", LOCAL "autostream=false\n", STATE_DISCONNECTED);
  assert(resolutions==2 && statuses==2 && remembered==2 && starts==1);
  assert(!strcmp(endpoint,"192.168.1.98"));
  run(LOCAL_CANCEL, "crb.", LOCAL "autostream=true\n", STATE_DISCONNECTED);
  assert(resolutions==1 && !statuses && !starts && !remembered);
  run(LOCAL_PREEMPT, "cb.", LOCAL "autostream=true\n", STATE_DISCONNECTED);
  assert(!resolutions && !statuses && !starts && !remembered && !is_error);
  run(LOCAL_TIMEOUT, "crr.", LOCAL "autostream=true\n", STATE_DISCONNECTED);
  assert(is_error && resolutions==1 && !statuses && !starts && !remembered);
  run(LOCAL_ERROR, "cr.", LOCAL, STATE_DISCONNECTED);
  assert(is_error && resolutions==1 && !statuses && !starts);
  run(LOCAL_EXIT, "cr", LOCAL, STATE_RESOLVING);
  assert(resolutions==1 && !statuses);
  run(PLAIN_DNS, "c.", "address=host.example\nautostream=false\n", STATE_CONNECTED);
  assert(statuses==1 && remembered==1);

  // The first discovered target is already resolved. Confirm it once and
  // ensure we neither issue a duplicate A query nor auto-launch a stream.
  run(BROWSE_SELECT, "..Ac.", NULL, STATE_CONNECTED);
  assert(searches==1 && !resolutions && statuses==1 && !starts && remembered==1);
  assert(pair_history_seen(DISCOVERED));
  assert(!fopen("warpu.conf","r")); // Connecting is not consent to save.
  // The A press on the first reply's frame cannot confirm an unseen row.
  // A second press connects. Disconnect and ensure we query the name anew.
  run(BROWSE_RENEW, ".AAcBAcr.", NULL, STATE_CONNECTED);
  assert(searches==1 && resolutions==1 && statuses==2 && remembered==2);
  assert(!strcmp(endpoint,"192.168.1.40"));
  run(BROWSE_EXIT, ".", NULL, STATE_DISCONNECTED);
  assert(searches==1 && !resolutions && !statuses);
  run(BROWSE_BACK, ".B.", NULL, STATE_DISCONNECTED);
  assert(searches==1 && !resolutions && !statuses);
  run(BROWSE_CUSTOM, "..A.", NULL, STATE_DISCONNECTED);
  assert(is_error && searches==1 && !statuses && !resolutions);
  run(BROWSE_REFRESH, "U.XX.Ac.", "auto_discover=false\n", STATE_CONNECTED);
  assert(searches==2 && !resolutions && statuses==1 && remembered==1);
  run(BROWSE_OFF, "..", "auto_discover=false\n", STATE_DISCONNECTED);
  assert(!searches && !resolutions && !statuses);
  switch_sessions();
  // Pin across launches, then replay an active and a stopped Sunshine game.
  run(LIB_PLAY,"cXYBGAcsdt","autostream=false\nquitappafter=true\n",STATE_DISCONNECTED);
  assert(starts==1 && launches==1 && lists==2 && !quits);
  run(LIB_RENAME,"cGAcs","autostream=false\n",STATE_CONNECTED);
  assert(is_error && !starts && !launches && lists==1);
  // A changed computer or a lost pairing must not replace the known wake
  // address, erase previous pairing history, or leave Home ready to launch.
  for (int i=LIB_MISMATCH; i<=LIB_UNPAIRED; ++i) {
    run(i,"cGAc","autostream=false\n",STATE_DISCONNECTED);
    assert(is_error && !lists && !launches && !paired && statuses==2);
    assert(remembered==1 && pair_history_seen(NUMERIC));
  }
  run(LIB_BUSY,"cGAcs","autostream=false\n",STATE_CONNECTED);
  assert(is_error && !lists && !launches && !quits);
  run(LIB_CANCEL,"cGB","autostream=false\n",STATE_CONNECTED);
  assert(!lists && !launches && statuses==1);
  run(LIB_RESUME,"cGAcsdt","autostream=false\n",STATE_DISCONNECTED);
  assert(starts==1 && launches==1 && lists==1 && !quits);
  printf("%d sessions passed including Switch shelf, local lookup, DHCP changes, discovery handoff and cleanup\n", sessions);
}

bool menu_touch_take(int *x, int *y) { (void)x; (void)y; return false; }

void artwork_clear(void) {}
void artwork_load_page(PAPP_LIST list, int first) { (void)list; (void)first; }
const uint8_t *artwork_get(int slot) { (void)slot; return NULL; }
void Font_Image(int x,int y,int w,int h,const uint8_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }

#include "../../src/wiiu/wake.h"
bool wake_remember(const char *address,const char *mac) {
  assert(address && mac);
  if (test==LOCAL_RELAY || test==LOCAL_RENEW) assert(!strcmp(address,LOGICAL));
  if (test>=BROWSE_SELECT && test<=BROWSE_REFRESH) assert(host_same(address,DISCOVERED));
  ++remembered;
  return true;
}
WakeResult wake_send(const char *address) { (void)address; return WAKE_UNKNOWN; }
