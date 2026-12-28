// SPDX-License-Identifier: GPL-3.0-or-later
#include <Limelight.h>
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "video_color.h"
#include "quick.h"
#include "delivery.h"

#ifdef NDEBUG
#error Enable assertions for this test
#endif

// The test runner includes the actual production functions at client.inc.
// Mocked API calls make the order of decoder, renderer and input steps explicit.
typedef struct { struct { void *image; unsigned width, height, pitch; } surface; } GX2Texture;
typedef int OSFastMutex;
typedef int OSEvent;
typedef int SDL_AudioDeviceID;
#define OSFastMutex_Lock(x) ((void)0)
#define OSFastMutex_Unlock(x) ((void)0)
#define OSResetEvent(x) ((void)0)
#define OSSignalEvent(x) ((void)0)
#define OSWaitEventWithTimeout(e,t) ((void)0)
#define WHBGfxBeginRenderTV() ((void)0)
#define WHBGfxClearColor(...) ((void)0)
#define WHBGfxFinishRenderTV() ((void)0)
#define WHBGfxBeginRenderDRC() ((void)0)
#define WHBGfxFinishRenderDRC() ((void)0)
#define WHBGfxFinishRender() ((void)0)
#define STATE_STOP_STREAM 7
#define millis() LiGetMillis()
#define VPAD_CHAN_0 0
#define VPADStopMotor(x) (motor = 0)
#define H264_ERROR_INVALID_SLICEHEADER 61
#define H264_ERROR_INVALID_PPS 24
#define H264_ERROR_INVALID_SPS 26

static uint64_t now;
static int ageCuts, heldUs, budgetEvent, budgetChanges;
static int dropped, status, decoderRc, sent, motor;
static int disable_gamepad, state, drawTV, drawDRC, lastFrame;
static uint32_t audioBytes, audioMs, audioTrims;
static int nextFrameOnWait;
static int volume = 100, quickDraws;
static bool panel, preview;
static int optical;
static void *gatedShader;
static int prepareCount, hudCount, levelsEvents, matrixEvents;
static const float *tvUniforms, *drcUniforms;
int quick_volume(void) { return volume; }
struct quick_frame quick_prepare_frame(void) {
  ++prepareCount;
  return (struct quick_frame){.panel = panel && !preview, .hud = !preview, .legacy = preview, .lab = optical};
}
#define draw_video(tex,drc,uniforms,hud,linear) do { assert((linear)==(optical>=25 ? optical-25 : optical>=3 && optical<=5 ? optical-3 : preview ? 0 : media_config.color.chroma_filter)); mock_draw(drc,uniforms,hud); } while (0)
static void mock_draw(bool drc, const float *uniforms, bool hud) {
  if (optical>=6 && optical<=9) {
    float expect[8];
    video_color_uniforms((video_color_t){.levels=optical<8 ? 1:2,.matrix=optical%2+1},expect);
    assert(!memcmp(expect,uniforms,sizeof expect));
  }
  if (drc) { ++drawDRC; drcUniforms = uniforms; }
  else { ++drawTV; tvUniforms = uniforms; }
  if (hud) ++hudCount;
}
static void Font_Draw(void) { ++quickDraws; }
static int VPADControlMotor(int c, uint8_t* pattern, int len)
{
  assert(c == 0 && len == 120);
  motor = pattern[0];
  return 0;
}
static void metrics_event(const char* label, int value) {
  if (!strcmp(label, "delivery_budget_us")) { budgetEvent=value; ++budgetChanges; }
  if (!strcmp(label, "effective_levels")) ++levelsEvents;
  if (!strcmp(label, "effective_matrix")) ++matrixEvents;
}
static void metrics_drop(uint32_t count) { dropped += count; }
static uint64_t metrics_us(void) { return now * 1000; }
uint64_t LiGetMillis(void) { return now; }
static void metrics_decode(PDECODE_UNIT du, uint64_t m, uint64_t u, int s) { status = s; }
static void metrics_present(uint32_t frame, uint64_t start, uint64_t ready, uint32_t age, unsigned stale) { lastFrame = frame; heldUs=age; ageCuts+=stale; }
static void metrics_audio(uint32_t ms, bool trimmed) { audioMs = ms; audioTrims += trimmed; }
typedef struct {
  uint8_t video_signal_type_present_flag, video_full_range_flag;
  uint8_t colour_description_present_flag, matrix_coefficients;
  uint8_t colour_primaries, transfer_characteristics, chroma_loc_info_present_flag;
  uint8_t chroma_sample_loc_type_top_field, chroma_sample_loc_type_bottom_field;
} H264DecodedVuiParameters;
typedef struct {
  int status, width, height, nextLine;
  void *framebuffer;
  uint8_t vui_parameters_present_flag;
  H264DecodedVuiParameters *vui_parameters;
} H264DecodeResult;
typedef struct { int frameCount; H264DecodeResult **decodeResults; } H264DecodeOutput;
static void frame_callback(H264DecodeOutput*);
static int outputMode, pending, flushes;
static uint8_t vuiPresent;
static H264DecodedVuiParameters *vui;
static void *prior;
static int H264DECFlush(void *d) { ++flushes; return 0; }
int LiGetPendingVideoFrames(void) { return pending; }
static int H264DECExecute(void *d, void *b) {
  H264DecodeResult r = {100, 864, 480, 1024, b, vuiPresent, vui}, *results[] = {&r};
  H264DecodeOutput out = {1,results};
  if (outputMode == 1) { prior = b; return 0; }
  if (outputMode == 8) r.framebuffer = prior;
  if (outputMode == 2) out.frameCount = 0;
  if (outputMode == 3) r.framebuffer = d;
  if (outputMode == 4) r.width = 1920;
  if (outputMode == 5) r.nextLine = 512;
  if (outputMode == 6) out.decodeResults = NULL;
  if (outputMode == 7) frame_callback(&out);
  frame_callback(&out);
  return decoderRc;
}
static int H264DECSetBitstream(void *d, uint8_t *b, int len, int z) { return 0; }
int LiSendMultiControllerEvent(short c, short m, int flags, unsigned char l, unsigned char r,
                               short x, short y, short u, short v)
{
  ++sent;
  return 0;
}
#define opus_multistream_decode(d,buf,n,out,frames,fec) (frames)
static void audio_ax_submit(const int16_t *pcm,unsigned n,unsigned gain) { assert(!"SDL default routed to AX"); }
static uint32_t SDL_GetQueuedAudioSize(int d) { return audioBytes; }
static int SDL_QueueAudio(int d, const void* data, uint32_t bytes)
{
  audioBytes += bytes;
  return 0;
}
static void WHBGfxBeginRender(void);
void wiiu_reset_rumble(void);

#include "client.inc"
int wiiu_display_age_ms;

// Simulate a newer frame decoded during the preceding display flip.
static void WHBGfxBeginRender(void)
{
  if (nextFrameOnWait) {
    yuv_texture_t *tex = wiiu_acquire_texture(textures);
    assert(tex);
    tex->frame_number = nextFrameOnWait;
    nextFrameOnWait = 0;
    wiiu_queue_frame(tex);
  }
}

static void test_input(void)
{
  wiiu_media_options(1, 1111, 700, true, true, true, true);
  assert(media_config.input_poll_ms == 8);
  assert(media_config.audio_samples == 1024);
  assert(media_config.audio_queue_ms == 60);
  wiiu_rumble(0, 0xffff, 0);
  update_rumble();
  assert(motor == 0);
  activeMask = 1;
  send_pad(0, 2, 0, 0, 0, 0, 0, 0);
  assert(sent == 0);
  wiiu_media_options(4, 512, 0, false, false, false, true);
  wiiu_rumble(1, 0xffff, 1);
  update_rumble();
  assert(motor == 0);
  wiiu_rumble(0, 0xffff, 0);
  update_rumble();
  assert(motor == 0xff);
  wiiu_rumble(0, 0, 0);
  update_rumble();
  assert(motor == 0);
  now = 100;
  send_pad(0, 2, 0, 0, 0, 0, 0, 0);
  assert(sent == 1);
  now += 8;
  send_pad(0, 2, 0, 0, 0, 0, 0, 0);
  assert(sent == 1);
  now++;
  send_pad(0, 0, 0, 0, 0, 0, 0, 0);
  assert(sent == 2);
  now += 50;
  send_pad(0, 0, 0, 0, 0, 0, 0, 0);
  assert(sent == 3);
  assert(!pad_timed_out(true, 1000));
  assert(!pad_timed_out(false, 1099));
  assert(pad_timed_out(false, 1100));
  assert(!pad_timed_out(false, 1120));
  assert(!pad_timed_out(true, 1200));
  assert(pad_timed_out(false, 1301));
  assert(!request_exit(4, true, false));
  now += 2999;
  assert(!request_exit(4, true, false));
  now++;
  assert(request_exit(4, true, false));
  assert(state == STATE_STOP_STREAM);
  assert(!request_exit(2, false, true));
  now += 749;
  assert(!request_exit(2, false, true));
  now++;
  assert(request_exit(2, false, true));
}

static void test_audio(void)
{
  samplesPerFrame = 240;
  channelCount = 2;
  bytesPerSecond = 48000 * channelCount * sizeof(short);
  queueLimit = bytesPerSecond / 20;
  for (int i = 0; i < 10; ++i)
    sdl_renderer_decode_and_play_sample(NULL, 0);
  assert(audioBytes == queueLimit && audioMs == 50 && !audioTrims);
  sdl_renderer_decode_and_play_sample(NULL, 0);
  assert(audioBytes == queueLimit && audioMs == 50 && audioTrims == 1);
  queueLimit = 0;
  sdl_renderer_decode_and_play_sample(NULL, 0);
  assert(audioMs == 55 && audioTrims == 1);
  short samples[480] = {32766, -32768};
  pcmBuffer = samples;
  volume = 50;
  sdl_renderer_decode_and_play_sample(NULL, 0);
  assert(samples[0]==16383 && samples[1]==-16384);
  volume = 0;
  sdl_renderer_decode_and_play_sample(NULL, 0);
  assert(!samples[0] && !samples[1]);
  volume = 100; pcmBuffer = NULL;
}

static void test_presentation(void)
{
  panel = true;
  wiiu_stream_draw();
  assert(quickDraws==2 && !readyCount);
  yuv_texture_t *sample = wiiu_acquire_texture(textures);
  sample->frame_number = 77;
  wiiu_queue_frame(sample);
  wiiu_stream_draw();
  assert(quickDraws==4 && lastFrame==77);
  now += 10;
  wiiu_stream_draw();
  assert(quickDraws==4); // A normal inter-frame gap must not blank live video.
  now += 150;
  wiiu_stream_draw();
  assert(quickDraws==6 && lastFrame==77);
  for (int i = 0; i < 2; ++i) {
    media_config.color.chroma_filter = 2;
    preview = i == 0;
    sample = wiiu_acquire_texture(textures);
    wiiu_queue_frame(sample);
    prepareCount = hudCount = 0;
    wiiu_stream_draw();
    assert(prepareCount == 1 && tvUniforms == drcUniforms);
    assert(tvUniforms == (preview ? video_legacy_uniforms : sample->color_uniforms));
    assert(hudCount == 2 * i && quickDraws == 6 + 2 * i);
  }
  int drawn = quickDraws;
  now += 180;
  optical=2;
  wiiu_stream_draw();
  assert(quickDraws==drawn);
  for (optical=5; optical<=27; optical+=22) {
    for (int available=0;available<=1;available++) {
      gatedShader=available ? &drawn : NULL;
      sample=wiiu_acquire_texture(textures);
      wiiu_queue_frame(sample);
      wiiu_stream_draw();
      drawn+=2*available;
      assert(quickDraws==drawn);
    }
  }
  panel = false;
  for (optical=3; optical<=9; optical++) {
    sample = wiiu_acquire_texture(textures);
    wiiu_queue_frame(sample);
    wiiu_stream_draw();
  }
  for (optical=25;optical<=27;optical++) {
    sample = wiiu_acquire_texture(textures);
    wiiu_queue_frame(sample);
    wiiu_stream_draw();
  }
  optical=0;
  for (int latest = 0; latest <= 1; ++latest) {
    wiiu_media_options(8, 1024, 60, latest, latest, false, false);
    wiiu_reset_frames();
    drawTV = drawDRC = 0;
    yuv_texture_t *tex = wiiu_acquire_texture(textures);
    tex->frame_number = 1;
    wiiu_queue_frame(tex);
    nextFrameOnWait = 2;
    wiiu_stream_draw();
    assert(lastFrame == (latest ? 2 : 1));
    assert(drawDRC == 1 && drawTV == !latest);
    if (!latest) wiiu_stream_draw();
    assert(lastFrame == 2 && !readyCount);
    for (unsigned i = 3; i <= 8; ++i) {
      tex = wiiu_acquire_texture(textures);
      tex->frame_number = i;
      wiiu_queue_frame(tex);
      wiiu_stream_draw();
    }
    assert(drawDRC == (latest ? 7 : 8) && drawTV == (latest ? 0 : 8));
  }
}

static void test_expiry(void)
{
  wiiu_media_options(8,1024,60,false,false,false,false);
  wiiu_reset_frames();
  int before=dropped;
  wiiu_display_age_ms=20;
  for (int i=0;i<2;++i) {
    yuv_texture_t *tex=wiiu_acquire_texture(textures);
    tex->frame_number=91+i;
    wiiu_queue_frame(tex);
    now+=20+i;
    nextFrameOnWait=101+i;
    wiiu_stream_draw();
    if (!i) {
      assert(lastFrame==91 && heldUs==20000 && !ageCuts);
      now+=100;
      wiiu_stream_draw();
      assert(lastFrame==101 && heldUs==100000 && !ageCuts);
    } else assert(lastFrame==102 && heldUs==0 && ageCuts==1);
  }
  assert(!readyCount && dropped==before+1);
  for(unsigned i=0;i<NUM_BUFFERS;i++) assert(!textures[i].in_use);
  wiiu_display_age_ms=0;
}

static void auto_output(unsigned interval, unsigned number)
{
  now += interval;
  yuv_texture_t *tex = wiiu_acquire_texture(textures);
  assert(tex);
  tex->frame_number = number;
  wiiu_queue_frame(tex);
}

static void test_auto_delivery(void)
{
  wiiu_display_age_ms = -1;
  wiiu_reset_frames();
  int before = dropped, cuts = ageCuts;
  auto_output(0,1);
  assert(budgetEvent==40000 && budgetChanges==1);
  wiiu_stream_draw();
  unsigned jitter[] = {17,30,3,16,17,17,16};
  for (unsigned i=0;i<7;i++) {
    auto_output(jitter[i],2+i);
    wiiu_stream_draw();
  }
  assert(budgetEvent==20000 && budgetChanges==2);
  // A replacement arriving during the flip wait is eligible. A reserved
  // decoder surface must never be treated as a completed replacement.
  yuv_texture_t *reserved = wiiu_acquire_texture(textures);
  auto_output(17,9);
  now+=21;
  nextFrameOnWait=10;
  wiiu_stream_draw();
  assert(lastFrame==10 && heldUs==0 && ageCuts==cuts+1 && dropped==before+1);
  assert(reserved->in_use && !readyCount);
  wiiu_release_texture(reserved);
  for (unsigned i=0;i<5;i++) {
    auto_output(33,11+i);
    wiiu_stream_draw();
  }
  assert(budgetEvent==40000 && budgetChanges==3);
  auto_output(33,16);
  auto_output(33,17);
  wiiu_stream_draw();
  assert(lastFrame==16 && heldUs==33000);
  now+=500;
  wiiu_stream_draw();
  assert(lastFrame==17 && heldUs==500000 && ageCuts==cuts+1);
  auto_output(0,18);
  assert(!cadence.count);
  wiiu_stream_draw();
  wiiu_reset_frames();
  assert(!cadence.budget_us);
  media_config.latest_frame=true;
  auto_output(17,19);
  auto_output(1,20);
  wiiu_stream_draw();
  assert(lastFrame==20 && budgetChanges==3 && !cadence.budget_us);
  media_config.latest_frame=false;
  wiiu_reset_frames();
  int baseline=dropped;
  unsigned drawn=0;
  for (unsigned i=1;i<=200000;++i) {
    auto_output(i%211==0 ? 500 : (i/300)%2 ? 33 : 16, i);
    if (i%3) { wiiu_stream_draw(); ++drawn; }
    assert(dropped-baseline+drawn+readyCount==i);
  }
  assert(ageCuts>cuts+1);
  while (readyCount) wiiu_release_texture(take_oldest());
  for (unsigned i=0;i<NUM_BUFFERS;i++) assert(!textures[i].in_use);
  wiiu_display_age_ms=0;
}

static void test_color(DECODE_UNIT *du)
{
  H264DecodedVuiParameters signal = {1, 1, 1, 1};
  vui = &signal;
  media_config.color = (video_color_config_t){
    .requested_range = COLOR_RANGE_LIMITED, .requested_space = COLORSPACE_REC_601,
  };
  // Absent VUI, null pointer, and missing signal flag must ignore field values.
  for (int i = 0; i < 3; ++i) {
    vuiPresent = i != 0;
    vui = i == 1 ? NULL : &signal;
    signal.video_signal_type_present_flag = i != 2;
    assert(wiiu_decoder_submit_decode_unit(du) == DR_OK);
    assert(last_color.levels == VIDEO_LEVELS_LIMITED && last_color.matrix == VIDEO_MATRIX_601);
    assert(last_color.levels_source == VIDEO_SOURCE_REQUEST && last_color.matrix_source == VIDEO_SOURCE_REQUEST);
    if (i != 2) wiiu_release_texture(take_oldest());
  }
  assert(levelsEvents == 1 && matrixEvents == 1);
  signal.video_signal_type_present_flag = 1;
  signal.colour_description_present_flag = 0;
  assert(wiiu_decoder_submit_decode_unit(du) == DR_OK && readyCount == 2);
  assert(last_color.levels == VIDEO_LEVELS_FULL && last_color.matrix == VIDEO_MATRIX_601);
  assert(last_color.levels_source == VIDEO_SOURCE_VUI && last_color.matrix_source == VIDEO_SOURCE_REQUEST);
  assert(levelsEvents == 2 && matrixEvents == 1);
  // An older queued surface must retain its own coefficients.
  assert(queued[0]->color_uniforms[0] == 16.0f / 255.0f && queued[1]->color_uniforms[0] == 0.0f);
  wiiu_release_texture(take_oldest());
  wiiu_release_texture(take_oldest());
  signal.colour_description_present_flag = 1;
  signal.matrix_coefficients = 6;
  signal.colour_primaries = signal.transfer_characteristics = 1;
  signal.chroma_loc_info_present_flag = 1;
  signal.chroma_sample_loc_type_bottom_field = 2;
  assert(wiiu_decoder_submit_decode_unit(du) == DR_OK);
  assert(last_color.matrix == VIDEO_MATRIX_601 && last_color.matrix_source == VIDEO_SOURCE_VUI);
  assert(last_signal[CHROMA_TOP]==0 && last_signal[CHROMA_BOTTOM]==2);
  assert(last_signal[PRIMARIES]==1 && last_signal[TRANSFER]==1);
  assert(levelsEvents == 2 && matrixEvents == 2); // Same matrix, new source.
  wiiu_release_texture(take_oldest());
  vui = NULL;
  vuiPresent = 0;
}

static void test_decode(void)
{
  for (int i = 0; i < NUM_BUFFERS; ++i) {
    textures[i].yTex.surface.image = textures + i;
    textures[i].yTex.surface.width = 854;
    textures[i].yTex.surface.height = 480;
    textures[i].yTex.surface.pitch = 1024;
  }
  decodebuffer = malloc(DECODER_BUFFER_SIZE + 64);
  LENTRY entry = {.length = DECODER_BUFFER_SIZE, .data = calloc(1, DECODER_BUFFER_SIZE)};
  DECODE_UNIT du = {.fullLength = DECODER_BUFFER_SIZE + 1, .bufferList = &entry};
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && status == 1);
  --du.fullLength;
  test_color(&du);
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_OK && status == 0);
  assert(readyCount == 1);
  wiiu_release_texture(take_oldest());
  --du.fullLength;
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && status == 2);
  entry.length = du.fullLength = 1;
  decoderRc = H264_ERROR_INVALID_SLICEHEADER;
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && status == 2);
  assert(!readyCount);
  decoderRc = 0;
  wiiu_display_age_ms = -1;
  outputMode = 1;
  du.frameNumber = 41;
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_OK && !readyCount && status == 4);
  outputMode = 8;
  H264DecodedVuiParameters signal = {1, 1, 1, 1};
  vuiPresent = 1;
  vui = &signal;
  du.frameNumber++;
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_OK && readyCount == 1);
  yuv_texture_t *delayed = take_oldest();
  assert(delayed->frame_number == 41 && delayed->yTex.surface.image == prior);
  assert(delayed->color_uniforms[0] == 0.0f && delayed->color_uniforms[4] > 1.57f);
  vuiPresent = 0;
  vui = NULL;
  wiiu_release_texture(delayed);
  wiiu_display_age_ms = 0;
  outputMode = 2;
  assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && !readyCount && flushes);
  for (outputMode = 3; outputMode <= 7; ++outputMode) {
    assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && status == 2);
    assert(!readyCount);
    for (unsigned i = 0; i < NUM_BUFFERS; i++) assert(!textures[i].in_use);
  }
  // Exercise the real bench wrapper, including a callback naming the prior
  // framebuffer. A submission number alone cannot identify the output.
  void *surface;
  unsigned exec, output_id;
  outputMode = 0;
  assert(bench_submit(entry.data, 1, 60, &exec, &surface, &output_id) == DR_OK);
  assert(output_id == 60 && surface && !readyCount);
  wiiu_release_texture(surface);
  outputMode = 1;
  assert(bench_submit(entry.data, 1, 61, &exec, &surface, &output_id) == DR_OK);
  assert(!output_id && !surface && !readyCount);
  outputMode = 8;
  assert(bench_submit(entry.data, 1, 62, &exec, &surface, &output_id) == DR_OK);
  assert(output_id == 61 && surface && !readyCount);
  wiiu_release_texture(surface);
  outputMode = 3;
  assert(bench_submit(entry.data, 1, 63, &exec, &surface, &output_id) == DR_NEED_IDR);
  assert(!output_id && !surface && !readyCount);
  for (unsigned i = 0; i < NUM_BUFFERS; i++) assert(!textures[i].in_use);
  outputMode = 0;
  pending = 3;
  wiiu_backlog_ms = 50;
  now = 4000;
  du.enqueueTimeMs = now - 60;
  for (int i = 0; i < 10; ++i) {
    if (i == 2) {
      assert(wiiu_decoder_submit_decode_unit(&du) == DR_NEED_IDR && status == 3);
    } else {
      du.frameType = i == 3 ? FRAME_TYPE_IDR : FRAME_TYPE_PFRAME;
      assert(wiiu_decoder_submit_decode_unit(&du) == DR_OK);
      wiiu_release_texture(take_oldest());
    }
  }
  wiiu_backlog_ms = 0;
  for (int latest = 0; latest <= 1; latest++) {
    wiiu_reset_frames();
    media_config.latest_frame = latest;
    yuv_texture_t* rendering = NULL;
    unsigned presented = 0, frozen = 0;
    dropped = 0;
    for (unsigned i = 1; i <= 200000; i++) {
      du.frameNumber = i;
      assert(wiiu_decoder_submit_decode_unit(&du) == DR_OK && status == 0);
      assert(readyCount >= 1 && readyCount <= (latest ? 1 : 2));
      if (rendering) {
        assert(rendering->in_use && rendering->frame_number == frozen);
        if (rand() % 2) {
          wiiu_release_texture(rendering);
          rendering = NULL;
        }
      }
      if (!rendering && rand() % 2) {
        rendering = take_oldest();
        frozen = rendering->frame_number;
        assert(frozen == i || (!latest && frozen == i - 1));
        presented++;
      }
      assert(dropped + presented + readyCount == i);
    }
    if (rendering) wiiu_release_texture(rendering);
    while (readyCount) wiiu_release_texture(take_oldest());
    for (unsigned i = 0; i < NUM_BUFFERS; i++) assert(!textures[i].in_use);
  }
  free(entry.data);
  free(decodebuffer);
}

int main(void)
{
  test_input();
  test_audio();
  test_presentation();
  test_expiry();
  test_auto_delivery();
  test_decode();
  puts("PASS 600000 frame transitions, IDR recovery, texture ownership, FIFO/latest, "
       "GamePad-only output, audio queue, input shortcuts, view-only mode and rumble.");
  return 0;
}
