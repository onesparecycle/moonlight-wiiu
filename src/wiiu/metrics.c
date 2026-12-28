// One producer per media callback, one low-priority SD writer. No printf,
// file I/O, allocation, or waits for SD in the video/audio/input callbacks.
#include "metrics.h"
#include "trial_meter.h"
#include <coreinit/fastmutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <gx2/mem.h>
#include <gx2/texture.h>
#include <gx2/utils.h>
#include <gx2r/surface.h>
#include <errno.h>
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../storage.h"
#ifndef LOG_DIR
#define LOG_DIR WARPU_PATH "/logs"
#endif
#ifndef DETAIL_LIMIT
#define DETAIL_LIMIT (32u * 1024u * 1024u)
#endif
#define RING_SIZE 2048
#define ROWS 6
#define COLUMNS 34

typedef struct {
  uint64_t us;
  enum { DECODE, PRESENT, DROP, AUDIO, EVENT, RESTART } kind;
  uint32_t frame;
  uint32_t bytes, assembly, queue, depth, decode;
  uint32_t host_tenth_ms, wait, render;
  int key, status;
  const char *label;
} Sample;

typedef struct {
  char line[ROWS][64];
  unsigned generation;
  bool warning;
} Panel;

static struct {
  OSFastMutex lock;
  Sample ring[RING_SIZE];
  atomic_uint read, write;
  atomic_bool ready[RING_SIZE];
  atomic_uint lost, polls, fresh;
  // The main thread and writer snapshot both clocks under lock. Never hold
  // it over queue processing, SD operations or a worker join.
  bool stop;
  uint64_t playback_end_us, stop_us;
  int overlay, logs;
  bool steam;
  uint32_t total_lost;
  TrialMeter trial;
  uint32_t video_draws, audio_blocks;
  struct {
    uint64_t sum[2][3]; // [video/audio][whole trial, first 10s, last 10s]
    uint32_t count[2][3], stale;
  } av;
  atomic_int progress;
  bool restarted;
  unsigned pending;
  Panel panel;
  LiveWindow live;
} session;

static OSThread writer;
static uint8_t writer_stack[128 * 1024] __attribute__((aligned(32)));
static atomic_bool active;
static OSTime origin;
static TrialResult last_trial;
static bool have_trial;

const TrialResult *metrics_last_trial(void)
{
  return have_trial ? &last_trial : NULL;
}

LiveWindow metrics_window(void)
{
  LiveWindow value={0};
  if (atomic_load(&active)) {
    OSFastMutex_Lock(&session.lock);
    value=session.live;
    OSFastMutex_Unlock(&session.lock);
  }
  return value;
}

int metrics_trial_progress(void)
{
  return atomic_load(&active) ? atomic_load(&session.progress) : TRIAL_OFF;
}

uint64_t metrics_us(void)
{
  // Subtract before converting to avoid overflow on long console uptimes.
  return OSTicksToMicroseconds(OSGetSystemTime() - origin);
}

static void record(Sample sample)
{
  if (!atomic_load(&active)) return;
  // Multiple producers reserve slots, then publish only after completing
  // the copy. A preempted producer can delay the consumer, never the game.
  unsigned write = atomic_load(&session.write);
  for (;;) {
    unsigned used = write - atomic_load(&session.read);
    if (used > RING_SIZE) {
      // The consumer advanced beyond this stale reservation snapshot.
      write = atomic_load(&session.write);
      continue;
    }
    if (used == RING_SIZE) {
      atomic_fetch_add(&session.lost, 1);
      return;
    }
    if (atomic_compare_exchange_weak(&session.write, &write, write + 1)) break;
  }
  sample.us = metrics_us();
  session.ring[write % RING_SIZE] = sample;
  atomic_store(&session.ready[write % RING_SIZE], true);
}

void metrics_restart_trial(void)
{
  record((Sample){.kind=RESTART});
}

void metrics_event(const char *event, int value)
{
  record((Sample){.kind = EVENT, .label = event, .status = value});
}

void metrics_steam_pending(unsigned pending)
{
  session.steam = true;
  session.pending = pending;
}

void metrics_decode(PDECODE_UNIT du, uint64_t start_ms, uint64_t start_us, int status)
{
  if (!atomic_load(&active)) return;
  uint32_t elapsed = metrics_us() - start_us;
  record((Sample){
    .kind = DECODE, .frame = du->frameNumber, .bytes = du->fullLength,
    .key = du->frameType == FRAME_TYPE_IDR, .status = status,
    .assembly = du->enqueueTimeMs >= du->receiveTimeMs ? du->enqueueTimeMs - du->receiveTimeMs : 0,
    .queue = start_ms >= du->enqueueTimeMs ? start_ms - du->enqueueTimeMs : 0,
    .depth = session.steam ? session.pending : (unsigned)LiGetPendingVideoFrames(), .decode = elapsed,
    .host_tenth_ms = du->frameHostProcessingLatency
  });
}

void metrics_drop(uint32_t count)
{
  record((Sample){.kind = DROP, .status = (int)count});
}

void metrics_present(uint32_t frame_number, uint64_t begin, uint64_t ready, uint32_t held_us, unsigned stale)
{
  record((Sample){.kind = PRESENT, .frame = frame_number, .queue = held_us, .depth = stale,
                  .wait = ready - begin, .render = metrics_us() - ready});
}

void metrics_audio(uint32_t queued_ms, bool trimmed)
{
  record((Sample){.kind = AUDIO, .queue = queued_ms, .status = trimmed});
}

void metrics_input(bool fresh)
{
  // May run from an alarm callback. No mutex or SDK calls here.
  if (!atomic_load(&active)) return;
  atomic_fetch_add_explicit(&session.polls, 1, memory_order_relaxed);
  if (fresh) atomic_fetch_add_explicit(&session.fresh, 1, memory_order_relaxed);
}

// The remainder of the statistics and logging code runs on the writer thread.
typedef struct {
  FILE *summary, *events, *frames;
  uint32_t detail_bytes;
  bool failed, limited;
} Logs;

static FILE *open_log(const char *base, const char *kind, const char *header)
{
  char path[176];
  snprintf(path, sizeof(path), "%s-%s.csv", base, kind);
  FILE *f = fopen(path, "wx");
  if (f && fputs(header, f) < 0) {
    fclose(f);
    f = NULL;
  }
  return f;
}

static void logs_open(Logs *log)
{
  if (!session.logs) return;
  if (mkdir(LOG_DIR, 0777) && errno != EEXIST) {
    log->failed = true;
    return;
  }
  char base[144];
  OSCalendarTime t;
  OSTicksToCalendarTime(OSGetTime(), &t);
  snprintf(base, sizeof(base), LOG_DIR "/%04d%02d%02d-%02d%02d%02d-%03d",
           t.tm_year, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, t.tm_msec);
  log->events = open_log(base, "events", "elapsed_us,event,value\n");
  log->summary = open_log(base, "summary",
    "elapsed_us,window_us,submitted,decoded,presented,video_bytes,peak_frame_bytes,idr,"
    "assembly_avg_ms,queue_avg_ms,pending_peak,decode_avg_us,decode_p95_us,"
    "gx2_wait_avg_us,gx2_wait_p95_us,draw_avg_us,draw_p95_us,"
    "dropped,oversized,decoder_errors,audio_peak_ms,audio_trims,"
    "input_polls,input_fresh,telemetry_lost\n");
  if (session.logs == 2) {
    log->frames = open_log(base, "frames",
      "elapsed_us,kind,frame,bytes,idr,host_tenth_ms,assembly_ms,queue_ms,pending,"
      "decode_us,status,gx2_wait_us,draw_us,held_us,stale_drops\n");
  }
  log->failed = !log->events || !log->summary || (session.logs == 2 && !log->frames);
}

static void flush_log(Logs *log, FILE **f, bool close_now)
{
  if (!*f) return;
  if (fflush(*f) || ferror(*f)) {
    log->failed = true;
    close_now = true;
  }
  if (close_now) {
    if (fclose(*f)) log->failed = true;
    *f = NULL;
  }
}

static void event(Logs *log, uint64_t us, const char *name, int value)
{
  if (log->events) fprintf(log->events, "%" PRIu64 ",%s,%d\n", us, name, value);
}

static void detail(Logs *log, const Sample *s)
{
  if (!log->frames) return;
  int n;
  if (s->kind == DECODE) {
    n = fprintf(log->frames, "%" PRIu64 ",decode,%u,%u,%d,%u,%u,%u,%u,%u,%d,,,,\n",
                s->us, s->frame, s->bytes, s->key, s->host_tenth_ms, s->assembly,
                s->queue, s->depth, s->decode, s->status);
  } else {
    n = fprintf(log->frames, "%" PRIu64 ",present,%u,,,,,,,,,%u,%u,%u,%u\n",
                s->us, s->frame, s->wait, s->render, s->queue, s->depth);
  }
  if (n < 0) {
    log->failed = true;
    flush_log(log, &log->frames, true);
  } else if ((log->detail_bytes += n) >= DETAIL_LIMIT) {
    log->limited = true;
    flush_log(log, &log->frames, true);
    event(log, s->us, "detail_limit", DETAIL_LIMIT);
  }
}

typedef struct {
  uint64_t sum;
  uint32_t samples[256], n;
} Distribution;

static void measure(Distribution *d, uint32_t us)
{
  d->sum += us;
  d->samples[d->n++ % 256] = us;
}

static int compare_u32(const void *p, const void *q)
{
  uint32_t a = *(const uint32_t *)p, b = *(const uint32_t *)q;
  return (a > b) - (a < b);
}

static uint32_t p95(Distribution *d)
{
  unsigned n = d->n > 256 ? 256 : d->n;
  if (!n) return 0;
  qsort(d->samples, n, sizeof(uint32_t), compare_u32);
  return d->samples[(n * 95 - 1) / 100];
}

typedef struct {
  uint32_t submitted, bytes, peak, idr, assembly, queue, depth;
  uint32_t oversized, errors, resync, dropped, audio_peak, trims;
  Distribution decode, wait, render;
} Window;

static void consume(Logs *log, Window *w, const Sample *s, uint64_t playback_end)
{
  TrialMeter *m=&session.trial;
  bool playing = s->us < playback_end;
  if (playing && s->kind==PRESENT) ++session.video_draws;
  if (playing && s->kind==AUDIO) ++session.audio_blocks;
  if (playing && trial_inside(m,s->us)) {
    if (s->kind==AUDIO || s->kind==PRESENT) {
      int audio=s->kind==AUDIO;
      uint64_t offset=s->us-m->start_us;
      uint64_t value=audio ? (uint64_t)s->queue*1000 : s->queue;
      int edge=offset<10000000 ? 1 : offset>=TRIAL_US-10000000 ? 2 : 0;
      session.av.sum[audio][0]+=value;
      ++session.av.count[audio][0];
      if (edge) {
        session.av.sum[audio][edge]+=value;
        ++session.av.count[audio][edge];
      }
      if (!audio) session.av.stale+=s->depth;
    }
    if (s->kind==DECODE && (s->status==1 || s->status==2)) ++m->result.errors;
    if (s->kind==DROP) m->result.drops+=(uint32_t)s->status;
    if (s->kind==AUDIO && s->status) ++m->result.trims;
  }
  switch (s->kind) {
    case RESTART:
      if (!playing) break;
      trial_reset(m);
      memset(&session.av,0,sizeof session.av);
      session.restarted=true;
      event(log,s->us,"meter_reset",1);
      break;
    case DECODE:
      w->submitted++;
      w->bytes += s->bytes;
      w->idr += s->key;
      if (s->bytes > w->peak) w->peak = s->bytes;
      w->assembly += s->assembly;
      w->queue += s->queue;
      if (s->depth > w->depth) w->depth = s->depth;
      if (s->status == 4) {
        event(log, s->us, "output_pending", s->frame);
      } else if (s->status == 0) {
        measure(&w->decode, s->decode);
      } else if (s->status == 1) {
        w->oversized++;
        event(log, s->us, "oversize_bytes", s->bytes);
      } else if (s->status == 3) {
        w->resync++;
        event(log, s->us, "backlog_resync_frame", s->frame);
      } else {
        w->errors++;
        event(log, s->us, "decoder_error_frame", s->frame);
      }
      detail(log, s);
      break;
    case PRESENT:
      if (playing) {
        if (!m->start_us) event(log,s->us,"meter_origin",1);
        trial_present(m,s->us);
      }
      measure(&w->wait, s->wait);
      measure(&w->render, s->render);
      detail(log, s);
      break;
    case DROP:
      w->dropped += s->status;
      event(log, s->us, "display_drop", s->status);
      break;
    case AUDIO:
      if (s->queue > w->audio_peak) w->audio_peak = s->queue;
      w->trims += s->status;
      break;
    case EVENT:
      event(log, s->us, s->label, s->status);
      break;
  }
}

static unsigned average(const Distribution *d)
{
  return d->n ? d->sum / d->n : 0;
}

// Only after all producers have stopped. Keep aggregate events available
// with summary logs as well as when the frame CSV has reached its cap.
static void finish_trial(Logs *log, uint64_t now)
{
  TrialResult r=trial_finish(&session.trial,session.playback_end_us);
  r.lost+=session.total_lost;
  r.width=last_trial.width; r.height=last_trial.height;
  r.fps=last_trial.fps; r.bitrate=last_trial.bitrate;
  r.video_draws=session.video_draws;
  r.audio_blocks=session.audio_blocks;
  r.have_display_queue=session.av.count[0][0]!=0;
  r.have_audio_queue=session.av.count[1][0]!=0;
  if (r.have_display_queue) r.mean_display_us=session.av.sum[0][0]/session.av.count[0][0];
  if (r.have_audio_queue) r.mean_audio_us=session.av.sum[1][0]/session.av.count[1][0];
  last_trial=r;
  // Keep the RC3.4 trial trailer intact. Missing queues stay unknown.
  static const char *names[2][3]={
    {"av_video_mean_us","av_video_first_us","av_video_last_us"},
    {"av_audio_mean_us","av_audio_first_us","av_audio_last_us"}
  };
  if (r.duration_us) event(log,now,"av_stale",session.av.stale);
  for (int i=0;i<2;++i) for (int j=0;j<3;++j) {
    uint32_t count=session.av.count[i][j];
    if (!count || (j && r.duration_us!=TRIAL_US)) continue;
    uint64_t value=session.av.sum[i][j]/count;
    if (value<=INT32_MAX) event(log,now,names[i][j],(int)value);
  }
  event(log,now,"slow_run_60",r.slow_run);
  event(log,now,"missed_peak_60",r.missed_peak);
  event(log,now,"sd_mode",session.logs);
  event(log,now,"trial_version",1);
#define RESULT(name) event(log,now,"trial_" #name,(int)r.name)
  RESULT(duration_us); RESULT(frames);
  RESULT(p50_us); RESULT(p95_us); RESULT(p99_us); RESULT(worst_us);
  RESULT(gap33); RESULT(gap50); RESULT(gap100);
  RESULT(drops); RESULT(errors); RESULT(trims); RESULT(lost);
#undef RESULT
  event(log,now,"trial_done",1);
}

static void summarize(Logs *log, Window *w, uint64_t now, uint64_t span, bool done)
{
  uint32_t polls = atomic_exchange(&session.polls, 0);
  uint32_t fresh = atomic_exchange(&session.fresh, 0);
  uint32_t lost = atomic_exchange(&session.lost, 0);
  session.total_lost+=lost;
  uint32_t dec = average(&w->decode), wait = average(&w->wait), draw = average(&w->render);
  uint32_t dec95 = p95(&w->decode), wait95 = p95(&w->wait), draw95 = p95(&w->render);
  uint32_t frames = w->submitted ? w->submitted : 1;
  uint32_t assembly10 = 10 * w->assembly / frames, queue10 = 10 * w->queue / frames;
  if (log->summary) {
    fprintf(log->summary,
      "%" PRIu64 ",%" PRIu64 ",%u,%u,%u,%u,%u,%u,%u.%u,%u.%u,%u,%u,%u,%u,%u,%u,%u,"
      "%u,%u,%u,%u,%u,%u,%u,%u\n",
      now, span, w->submitted, w->decode.n, w->render.n, w->bytes, w->peak, w->idr,
      assembly10 / 10, assembly10 % 10, queue10 / 10, queue10 % 10, w->depth,
      dec, dec95, wait, wait95, draw, draw95, w->dropped, w->oversized, w->errors,
      w->audio_peak, w->trims, polls, fresh, lost);
  }
  if (done) {
    finish_trial(log,now);
    event(log, now, "stop", 0);
  }
  uint64_t before_flush = metrics_us();
  flush_log(log, &log->summary, done);
  flush_log(log, &log->events, done);
  flush_log(log, &log->frames, done);
  if (done) {
    last_trial.logged=session.logs && !log->failed;
    last_trial.sd_error=log->failed;
    last_trial.limited=log->limited;
    have_trial=true;
  }
  if (!done && log->events)
    event(log, now, "sd_flush_us", (int)(metrics_us() - before_flush));
  if (done || !span) return;
  unsigned fps = ((uint64_t)w->render.n * 1000000 + span / 2) / span;
  OSFastMutex_Lock(&session.lock);
  session.live=(LiveWindow){
    .window=session.live.window+1,.fps=fps,.decode_us=dec,.p95_us=dec95,.draw_us=draw,
    .queue_us=(uint64_t)w->queue*1000/frames,.audio_ms=w->audio_peak,
    .drops=w->dropped,.errors=w->errors+w->oversized+w->resync,.loss=lost,
    .submitted=w->submitted,.decoded=w->decode.n,.assembly_us=(uint64_t)w->assembly*1000/frames,.span_ms=span/1000
  };
  OSFastMutex_Unlock(&session.lock);
  if (!session.overlay) return;
  unsigned kbps = (uint64_t)w->bytes * 8000 / span;
  const char *sd = !session.logs ? "OFF" : log->failed ? "ERR" : log->limited ? "CAP" : "OK";
  Panel p = {.warning = log->failed || lost || w->errors || w->oversized || w->dropped};
#define ROW(i, ...) snprintf(p.line[i], sizeof(p.line[i]), __VA_ARGS__)
  ROW(0, "%u FPS DEC %u.%uMS DROP %u SD %s", fps, dec / 1000, dec / 100 % 10, w->dropped, sd);
  ROW(1, "%u KBPS  PEAK %uK  IDR %u", kbps, w->peak / 1024, w->idr);
  ROW(2, "RX %u.%uMS  Q %u.%uMS  DEPTH %u", assembly10 / 10, assembly10 % 10,
      queue10 / 10, queue10 % 10, w->depth);
  ROW(3, "GX2 WAIT %u.%uMS  DRAW %u.%uMS", wait / 1000, wait / 100 % 10,
      draw / 1000, draw / 100 % 10);
  ROW(4, "AUDIO %uMS  PAD %u/%u", w->audio_peak, fresh, polls);
  ROW(5, "LARGE %u  ERR %u  LOG LOSS %u", w->oversized, w->errors, lost);
  if (session.restarted && !lost && !w->errors && !w->oversized) {
    int t=atomic_load(&session.progress);
    if (t==TRIAL_WAITING) ROW(5,"TEST WAITING FOR VIDEO");
    else if (t<TRIAL_WARMUP) ROW(5,"WARMUP %d/15 S",t);
    else if (t<TRIAL_TOTAL) ROW(5,"TEST %d/60 S",t-TRIAL_WARMUP);
    else ROW(5,"TEST DONE  LEFT ON HOME");
  }
#undef ROW
  OSFastMutex_Lock(&session.lock);
  p.generation = session.panel.generation + 1;
  session.panel = p;
  OSFastMutex_Unlock(&session.lock);
}

static int writer_main(int argc, const char **argv)
{
  (void)argc;
  (void)argv;
  Logs log = {0};
  Window window = {0};
  uint64_t last = 0;
  logs_open(&log);
  for (;;) {
    // Take only the published prefix before reading the playback cutoff.
    // A producer can be preempted between reserving a slot and timestamping it.
    uint32_t cursor = atomic_load(&session.read), end = cursor;
    uint32_t reserved = atomic_load(&session.write);
    while (end != reserved && atomic_load(&session.ready[end % RING_SIZE])) ++end;
    OSFastMutex_Lock(&session.lock);
    bool done = session.stop;
    uint64_t now = done ? session.stop_us : metrics_us();
    uint64_t playback_end = session.playback_end_us;
    OSFastMutex_Unlock(&session.lock);
    // A stop can race the scan above. All producers have now joined, so the
    // final published prefix extends all the way to the last reservation.
    if (done) end = atomic_load(&session.write);
    while (cursor != end) {
      Sample s = session.ring[cursor % RING_SIZE];
      atomic_store(&session.ready[cursor % RING_SIZE], false);
      atomic_store(&session.read, ++cursor);
      consume(&log, &window, &s, playback_end);
    }
    atomic_store(&session.progress,trial_elapsed(&session.trial,now < playback_end ? now : playback_end));
    if (done || now - last >= 1000000) {
      summarize(&log, &window, now, now - last, done);
      if (done) return 0;
      memset(&window, 0, sizeof(window));
      last = now;
    }
    OSSleepTicks(OSMillisecondsToTicks(40));
  }
}

// Use the menu's existing shader with a tiny independent HUD texture. Redraw it
// only once per statistics window. Coordinates are in GamePad pixel units.
extern void Font_DrawQuad(GX2Texture *texture, const float *vertices);
static GX2Texture hud;
static float vertices[16] __attribute__((aligned(GX2_VERTEX_BUFFER_ALIGNMENT)));
static bool hud_ready, drawn_tv;
static unsigned displayed;

static bool create_hud(void)
{
  const int width = 16 + COLUMNS * 10, height = 8 + (session.overlay == 1 ? 18 : ROWS * 18);
  hud = (GX2Texture){0};
  hud.surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  hud.surface.use = GX2_SURFACE_USE_TEXTURE;
  hud.surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
  hud.surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  hud.surface.width = width;
  hud.surface.height = height;
  hud.surface.depth = hud.surface.mipLevels = 1;
  hud.viewNumSlices = hud.viewNumMips = 1;
  hud.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
  if (!GX2RCreateSurface(&hud.surface, GX2R_RESOURCE_BIND_TEXTURE |
        GX2R_RESOURCE_USAGE_CPU_WRITE | GX2R_RESOURCE_USAGE_GPU_READ)) return false;
  GX2InitTextureRegs(&hud);
  float l = -1 + 16.f / 854, r = l + width * 2.f / 854;
  float t =  1 - 16.f / 480, b = t - height * 2.f / 480;
  float quad[16] = {l,b,0,1, r,b,1,1, r,t,1,0, l,t,0,0};
  memcpy(vertices, quad, sizeof(quad));
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, vertices, sizeof(vertices));
  return true;
}

// Four bits per row, doubled for contrast at native 480p.
static const uint32_t glyph[128] = {
  ['0']=0x6999996, ['1']=0x2622227, ['2']=0x691248F, ['3']=0xE11611E,
  ['4']=0x1359F11, ['5']=0xF88E11E, ['6']=0x688E996, ['7']=0xF112244,
  ['8']=0x6996996, ['9']=0x6997116, ['.']=0x0000066, ['/']=0x1122244,
  ['A']=0x699F999, ['B']=0xE99E99E, ['C']=0x7888887, ['D']=0xE99999E,
  ['E']=0xF88E88F, ['F']=0xF88E888, ['G']=0x788B997, ['H']=0x999F999,
  ['I']=0x7222227, ['J']=0x1111196, ['K']=0x99ACA99, ['L']=0x888888F,
  ['M']=0x9FF9999, ['N']=0x9DDBB99, ['O']=0x6999996, ['P']=0xE99E888,
  ['Q']=0x69999A5, ['R']=0xE99EA99, ['S']=0x788611E, ['T']=0x7222222,
  ['U']=0x9999996, ['V']=0x9999966, ['W']=0x9999FF9, ['X']=0x9996999,
  ['Y']=0x5552222, ['Z']=0xF11248F
};

static bool update_hud(const Panel *panel)
{
  uint32_t *pixels = GX2RLockSurfaceEx(&hud.surface, 0, GX2R_RESOURCE_BIND_NONE);
  if (!pixels) return false;
  // Wii U stores packed RGBA in big-endian byte order.
  uint32_t accent = panel->warning ? 0xFFB65BFF : 0x5FF0CBFF;
  unsigned pitch = hud.surface.pitch;
  for (unsigned y = 0; y < hud.surface.height; ++y)
    for (unsigned x = 0; x < hud.surface.width; ++x)
      pixels[y * pitch + x] = x < 3 ? accent : 0x06121DE0;
  unsigned lines = session.overlay == 1 ? 1 : ROWS;
  for (unsigned row = 0; row < lines; ++row) {
    for (unsigned i = 0; i < COLUMNS && panel->line[row][i]; ++i) {
      uint32_t bits = glyph[panel->line[row][i] & 127];
      for (unsigned y = 0; y < 7; ++y) {
        for (unsigned x = 0; x < 4; ++x) {
          if (!(bits & (1u << (27 - y * 4 - x)))) continue;
          uint32_t *p = pixels + (6 + row * 18 + y * 2) * pitch + 9 + i * 10 + x * 2;
          p[0] = p[1] = p[pitch] = p[pitch + 1] = row ? 0xF2F9FFFF : accent;
        }
      }
    }
  }
  GX2RUnlockSurfaceEx(&hud.surface, 0, GX2R_RESOURCE_BIND_NONE);
  return true;
}

void metrics_draw(bool drc)
{
  if (!hud_ready) return;
  // Never update a texture between TV and DRC draws of the same frame.
  if (!drc || !drawn_tv) {
    OSFastMutex_Lock(&session.lock);
    Panel panel = session.panel;
    OSFastMutex_Unlock(&session.lock);
    if (displayed != panel.generation && update_hud(&panel)) displayed = panel.generation;
  }
  drawn_tv = !drc;
  if (displayed) Font_DrawQuad(&hud, vertices);
}

void metrics_end_playback(void)
{
  if (!atomic_load(&active)) return;
  OSFastMutex_Lock(&session.lock);
  if (session.playback_end_us == UINT64_MAX) session.playback_end_us = metrics_us();
  OSFastMutex_Unlock(&session.lock);
}

void metrics_stop(void)
{
  if (atomic_exchange(&active, false)) {
    OSFastMutex_Lock(&session.lock);
    session.stop_us = metrics_us();
    if (session.playback_end_us == UINT64_MAX) session.playback_end_us = session.stop_us;
    session.stop = true;
    OSFastMutex_Unlock(&session.lock);
    OSJoinThread(&writer, NULL);
  }
  if (hud_ready) {
    GX2RDestroySurfaceEx(&hud.surface, GX2R_RESOURCE_BIND_NONE);
    hud_ready = false;
  }
}

void metrics_start(int overlay, int logs, int width, int height, int fps,
                   int bitrate, int packet_size)
{
  metrics_stop();
  have_trial=false;
  last_trial=(TrialResult){.width=width,.height=height,.fps=fps,.bitrate=bitrate};
  origin = OSGetSystemTime();
  if (!overlay && !logs) return;
  memset(&session, 0, sizeof(session));
  OSFastMutex_Init(&session.lock, "Telemetry");
  session.playback_end_us = UINT64_MAX;
  atomic_store(&session.progress,TRIAL_WAITING);
  session.overlay = overlay;
  session.logs = logs;
  session.panel.generation = 1;
  strcpy(session.panel.line[0], "MEASURING");
  displayed = 0;
  drawn_tv = false;
  if (overlay) hud_ready = create_hud();
  if (!OSCreateThread(&writer, writer_main, 0, NULL, writer_stack + sizeof(writer_stack),
                      sizeof(writer_stack), 18, OS_THREAD_ATTRIB_AFFINITY_ANY)) {
    strcpy(session.panel.line[0], "TELEMETRY UNAVAILABLE");
    session.panel.warning = true;
    return;
  }
  OSSetThreadName(&writer, "WarpUMetrics");
  atomic_store(&active, true);
  metrics_event("width", width);
  metrics_event("height", height);
  metrics_event("fps", fps);
  metrics_event("bitrate_kbps", bitrate);
  metrics_event("packet_bytes", packet_size);
  if (overlay && !hud_ready) metrics_event("hud_error", 1);
  OSResumeThread(&writer);
}
