// Host integration test for the real Steam lifecycle and packet bridge.
#include "steam.h"
#include "wiiu.h"
#include "session.h"
#include <SDL2/SDL_thread.h>
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct SDL_Thread { pthread_t id; int (*fn)(void *); void *arg; };
static int fail_audio_thread;
static void *run(void *arg) { SDL_Thread *t = arg; t->fn(t->arg); return NULL; }
SDL_Thread *SDL_CreateThreadWithStackSize(int (*fn)(void *), const char *name, unsigned stack, void *arg) {
    (void)stack;
    if (fail_audio_thread && !strcmp(name, "SteamAudio")) return NULL;
    SDL_Thread *t = malloc(sizeof *t); assert(t); t->fn = fn; t->arg = arg;
    assert(!pthread_create(&t->id, NULL, run, t)); return t;
}
void SDL_WaitThread(SDL_Thread *t, int *status) { (void)status; assert(!pthread_join(t->id, NULL)); free(t); }
void SDL_Delay(unsigned ms) { usleep(ms * 1000); }
uint64_t LiGetMillis(void) { return now_ms(); }
int is_error, disable_gamepad;
char message_buffer[1024];
wiiu_media_config_t media_config;
static atomic_int entered, starts, stops, requests, submits, audio_init, audio_end, decoder_end;
static atomic_int audio_plays, submit_entered, allow_submit;
static int mode, input_starts, input_stops, attached, dsu_stops, metrics_stops, home, draws;
static bool playback_ended;
enum { CANCEL, REQUEST_FAIL, START_FAIL, PLAY, DECODE_FAIL, SECURE, AUDIO_STALL, AUDIO_THREAD_FAIL };
struct sl_session { sl_callbacks cb; int step; };
static struct sl_session fake;
static const uint8_t frame[] = {0, 0, 0, 1, 0x65};
int request_stream(const sl_config *cfg, const char *ip, int *port, uint8_t *key, size_t *len,
                   char *err, size_t errlen, const atomic_int *cancel) {
    (void)err; (void)errlen; assert(!strcmp(ip, "192.168.1.2")); assert(cfg->secret_len == 32);
    atomic_store(&entered, 1);
    if (mode == CANCEL) { while (!atomic_load(cancel)) SDL_Delay(1); return -1; }
    if (mode == REQUEST_FAIL) return -1;
    *port = 27036; key[0] = 1; *len = 16; return 0;
}
sl_session *session_start(const sl_config *cfg, const char *ip, int port, const uint8_t *key, size_t len, const sl_callbacks *cb) {
    (void)cfg; (void)ip; assert(port == 27036 && len == 16 && key[0] == 1); atomic_fetch_add(&starts, 1);
    if (mode == START_FAIL) return NULL;
    fake = (struct sl_session){.cb = *cb};
    cb->video_start(cb->ctx, SL_CODEC_H264, 640, 480);
    cb->audio_start(cb->ctx, SL_CODEC_OPUS, 48000, 2);
    cb->video_timing(cb->ctx, now_ms()-7, now_ms()-3);
    cb->video_frame(cb->ctx, frame, sizeof frame, true);
    cb->audio_frame(cb->ctx, frame, sizeof frame);
    return &fake;
}
void session_stop(sl_session *s) { assert(s == &fake); assert(!attached); atomic_fetch_add(&stops, 1); }
int session_phase(sl_session *s) {
    assert(s == &fake);
    if (mode == SECURE) return SL_PHASE_ENDED;
    if (mode == DECODE_FAIL && atomic_load(&requests) && s->step++ == 0)
        s->cb.video_frame(s->cb.ctx, frame, sizeof frame, true);
    return SL_PHASE_STREAMING;
}
int session_activity(sl_session *s) { (void)s; return mode == SECURE ? SL_ACTIVITY_SECURE_DESKTOP : 0; }
void session_request_keyframe(sl_session *s) { assert(s == &fake); atomic_fetch_add(&requests, 1); }
int H264DECGetImageSize(const uint8_t *p, size_t n, int unused, int32_t *w, int32_t *h) { (void)p; (void)n; (void)unused; *w = 640; *h = 480; return 0; }
static int setup(int fmt, int w, int h, int fps, void *ctx, int flags) { (void)fmt; (void)ctx; (void)flags; assert(w == 640 && h == 480 && fps == 60); return 0; }
static int submit(PDECODE_UNIT du) { assert(du->frameType == FRAME_TYPE_IDR); assert(du->enqueueTimeMs >= du->receiveTimeMs + 3); int n = atomic_fetch_add(&submits, 1); if (mode == AUDIO_STALL && !n) { atomic_store(&submit_entered, 1); while (!atomic_load(&allow_submit)) SDL_Delay(1); } return mode == DECODE_FAIL && !n ? DR_NEED_IDR : DR_OK; }
static void decoder_cleanup(void) { atomic_fetch_add(&decoder_end, 1); }
DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu = {.setup = setup, .submitDecodeUnit = submit, .cleanup = decoder_cleanup};
static int sound_init(int cfg, const POPUS_MULTISTREAM_CONFIGURATION opus, void *ctx, int flags) { (void)cfg; (void)ctx; (void)flags; assert(opus->sampleRate == 48000); atomic_fetch_add(&audio_init, 1); return 0; }
static void sound_cleanup(void) { atomic_fetch_add(&audio_end, 1); }
static void sound_play(char *p, int n) { assert(p && n == (int)sizeof frame); atomic_fetch_add(&audio_plays, 1); }
AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu = {.init = sound_init, .cleanup = sound_cleanup, .decodeAndPlaySample = sound_play};
void wiiu_media_options(unsigned a, unsigned b, unsigned c, bool d, bool e, bool f, bool g) { (void)a;(void)b;(void)c;(void)d;(void)e; media_config.viewonly=f; media_config.rumble=g; }
void wiiu_rumble(unsigned short a, unsigned short b, unsigned short c) { (void)a;(void)b;(void)c; }
void wiiu_reset_rumble(void) {}
bool wiiu_start_dsu(const char *h, bool m) { (void)h; (void)m; return false; }
void wiiu_stop_dsu(void) { ++dsu_stops; }
uint32_t wiiu_input_buttons_triggered(void) { return mode == CANCEL ? 0x4000 : 0; }
void wiiu_steam_input(sl_session *s) { attached = s != NULL; }
void start_input_thread(void) { assert(attached); ++input_starts; }
void stop_input_thread(void) { assert(attached && playback_ended); ++input_stops; }
void wiiu_proc_set_home_enabled(int enabled) { home = enabled; }
void wiiu_stream_draw(void) { ++draws; }
void metrics_start(int a,int b,int c,int d,int e,int f,int g) { (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g; playback_ended=false; }
void metrics_end_playback(void) { assert(!playback_ended); playback_ended=true; }
void metrics_event(const char *name, int v) { (void)name;(void)v; }
void metrics_steam_pending(unsigned depth) { assert(depth < 2); }
void metrics_stop(void) { assert(playback_ended); ++metrics_stops; }
static void wait_for(atomic_int *v, int n) { for (int i=0; i<3000 && atomic_load(v)<n; ++i) SDL_Delay(1); assert(atomic_load(v)>=n); }
static void wait_done(void) { for (int i=0; i<3000; ++i) { if (!steam_tick()) return; SDL_Delay(1); } assert(!"session did not end"); }
static void reset(int scenario) { mode=scenario; fail_audio_thread=scenario==AUDIO_THREAD_FAIL; atomic_store(&entered,0); atomic_store(&starts,0); atomic_store(&stops,0); atomic_store(&requests,0); atomic_store(&submits,0); atomic_store(&audio_init,0); atomic_store(&audio_end,0); atomic_store(&decoder_end,0); atomic_store(&audio_plays,0); atomic_store(&submit_entered,0); atomic_store(&allow_submit,0); input_starts=input_stops=attached=draws=0; }
int main(int argc, char **argv) {
    assert(argc == 2);
    CONFIGURATION c = {0}; c.address="192.168.1.2"; c.stream.width=640; c.stream.height=480; c.stream.fps=60; c.stream.bitrate=5000;
    assert(strlen(argv[1]) < sizeof c.key_dir); strcpy(c.key_dir, argv[1]);
    char path[4200]; snprintf(path,sizeof path,"%s/steam-%s.bin",c.key_dir,c.address);
    FILE *f=fopen(path,"wb"); assert(f); uint8_t profile[56]={0}; memcpy(profile,"WUSTEAM1",8); profile[8]=1; memset(profile+24,0x42,32); assert(fwrite(profile,1,sizeof profile,f)==sizeof profile); assert(!fclose(f));
    reset(CANCEL); assert(steam_begin(&c)); wait_for(&entered,1); assert(!steam_tick()); steam_end(); assert(!atomic_load(&starts) && !is_error && home);
    reset(REQUEST_FAIL); assert(steam_begin(&c)); wait_done(); steam_end(); assert(is_error && strstr(message_buffer,"did not start") && !atomic_load(&starts));
    reset(START_FAIL); assert(steam_begin(&c)); wait_done(); steam_end(); assert(is_error && atomic_load(&starts)==1 && !atomic_load(&stops));
    reset(SECURE); assert(steam_begin(&c)); wait_done(); steam_end(); assert(strstr(message_buffer,"locked desktop") && atomic_load(&stops)==1 && atomic_load(&audio_end)==1);
    reset(DECODE_FAIL); assert(steam_begin(&c)); wait_for(&submits,2); for (int i=0; i<3000 && !input_starts; ++i) { assert(steam_tick()); SDL_Delay(1); } assert(input_starts==1 && draws && atomic_load(&requests)>=1); steam_end(); assert(input_stops==1 && !attached && atomic_load(&stops)==1 && atomic_load(&audio_end)==1 && atomic_load(&decoder_end)==1 && !is_error && home);
    reset(PLAY); assert(steam_begin(&c)); wait_for(&submits,1); for (int i=0; i<3000 && !input_starts; ++i) { assert(steam_tick()); SDL_Delay(1); } assert(input_starts==1); steam_end(); assert(input_stops==1 && atomic_load(&stops)==1 && atomic_load(&decoder_end)==1 && atomic_load(&audio_end)==1);
    reset(AUDIO_STALL); assert(steam_begin(&c)); wait_for(&submit_entered,1);
    // Audio queued after video submission blocks must still be consumed.
    fake.cb.audio_frame(fake.cb.ctx, frame, sizeof frame); wait_for(&audio_plays,2);
    assert(atomic_load(&submits)==1); atomic_store(&allow_submit,1); steam_end();
    assert(atomic_load(&stops)==1 && atomic_load(&audio_end)==1 && atomic_load(&decoder_end)==1);
    reset(AUDIO_THREAD_FAIL); assert(steam_begin(&c)); wait_for(&submits,1); steam_end();
    assert(atomic_load(&audio_init)==1 && atomic_load(&audio_end)==1 && atomic_load(&decoder_end)==1);
    reset(PLAY); c.dsu=true; int old=dsu_stops; assert(!steam_begin(&c)); assert(is_error && strstr(message_buffer,"DSU unavailable") && dsu_stops==old+1 && !atomic_load(&starts));
    assert(metrics_stops==9); assert(!unlink(path)); puts("steam lifecycle: ok"); return 0;
}
