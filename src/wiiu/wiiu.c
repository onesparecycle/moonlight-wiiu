#include "wiiu.h"
#include "decoder_lab.h"
#include "metrics.h"
#include "quick.h"
#include "delivery.h"
#include <coreinit/event.h>
#include <coreinit/time.h>

#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include <stdarg.h>

#include <whb/proc.h>
#include <whb/gfx.h>
#include <coreinit/fastmutex.h>
#include <gx2/mem.h>
#include <gx2/event.h>
#include <gx2/state.h>
#include <gx2/draw.h>
#include <gx2/registers.h>

#include "shaders/display.h"
#include "shaders/gated.h"
static GX2PixelShader *gatedShader;

#define ATTRIB_SIZE (8 * 2 * sizeof(float))
#define ATTRIB_STRIDE (4 * sizeof(float))

static GX2Sampler screenSamp, uvLinear;
static WHBGfxShaderGroup shaderGroup;

static float* tvAttribs;
static float* drcAttribs;

static float tvScreenSize[2];
static float drcScreenSize[2];

wiiu_media_config_t media_config = {.input_poll_ms = 8, .audio_samples = 1024, .audio_queue_ms = 60};

void wiiu_media_options(unsigned input_poll_ms, unsigned audio_samples,
                        unsigned audio_queue_ms, bool gamepad_only, bool latest_frame,
                        bool viewonly, bool rumble)
{
  media_config.input_poll_ms = input_poll_ms >= 2 && input_poll_ms <= 16 ? input_poll_ms : 8;
  media_config.audio_samples = audio_samples >= 256 && audio_samples <= 4096 &&
                                !(audio_samples & (audio_samples - 1)) ? audio_samples : 1024;
  media_config.audio_queue_ms = audio_queue_ms <= 500 ? audio_queue_ms : 60;
  media_config.gamepad_only = gamepad_only;
  media_config.latest_frame = latest_frame;
  media_config.viewonly = viewonly;
  media_config.rumble = rumble;
  wiiu_reset_rumble();
}

// One decoder, one renderer. A texture is in use from acquisition through
// WHBGfxFinishRender (including GX2DrawDone). Only queued frames may be evicted.
static OSFastMutex queueMutex;
static OSEvent frameReady;
static yuv_texture_t* queued[NUM_BUFFERS];
static unsigned readyCount;
static delivery_cadence_t cadence;
static unsigned nextTexture;
static unsigned tvClears;
static uint64_t last_video;

void wiiu_reset_frames(void)
{
  // Called before the first decode of each session, when there are no users.
  readyCount = nextTexture = 0;
  cadence = (delivery_cadence_t){0};
  last_video = 0;
  tvClears = media_config.gamepad_only ? 3 : 0;
  OSResetEvent(&frameReady);
}

void wiiu_stream_init(uint32_t width, uint32_t height)
{
  OSFastMutex_Init(&queueMutex, "");
  OSInitEvent(&frameReady, FALSE, OS_EVENT_MODE_AUTO);

  if (!WHBGfxLoadGFDShaderGroup(&shaderGroup, 0, display_gsh)) {
    printf("Cannot load shader\n");
  }

  WHBGfxInitShaderAttribute(&shaderGroup, "in_pos", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32);
  WHBGfxInitShaderAttribute(&shaderGroup, "in_texCoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32);

  if (!WHBGfxInitFetchShader(&shaderGroup)) {
    printf("cannot init shader\n");
  }

  gatedShader = WHBGfxLoadGFDPixelShader(0, gated_gsh);
  GX2InitSampler(&screenSamp, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_XY_FILTER_MODE_POINT);

  // Clamp so the bilinear footprint at the edge cannot wrap to the opposite side.
  GX2InitSampler(&uvLinear, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
  GX2ColorBuffer* cb = WHBGfxGetTVColourBuffer();
  tvScreenSize[0] = 1.0f / (float) cb->surface.width;
  tvScreenSize[1] = 1.0f / (float) cb->surface.height;

  tvAttribs = memalign(GX2_VERTEX_BUFFER_ALIGNMENT, ATTRIB_SIZE);
  int i = 0;

  tvAttribs[i++] = 0.0f;                      tvAttribs[i++] = 0.0f;
  tvAttribs[i++] = 0.0f;                      tvAttribs[i++] = 0.0f;

  tvAttribs[i++] = (float) cb->surface.width; tvAttribs[i++] = 0.0f;
  tvAttribs[i++] = 1.0f;                      tvAttribs[i++] = 0.0f;

  tvAttribs[i++] = (float) cb->surface.width; tvAttribs[i++] = (float) cb->surface.height;
  tvAttribs[i++] = 1.0f;                      tvAttribs[i++] = 1.0f;

  tvAttribs[i++] = 0.0f;                      tvAttribs[i++] = (float) cb->surface.height;
  tvAttribs[i++] = 0.0f;                      tvAttribs[i++] = 1.0f;
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, tvAttribs, ATTRIB_SIZE);

  cb = WHBGfxGetDRCColourBuffer();
  drcScreenSize[0] = 1.0f / (float) cb->surface.width;
  drcScreenSize[1] = 1.0f / (float) cb->surface.height;

  drcAttribs = memalign(GX2_VERTEX_BUFFER_ALIGNMENT, ATTRIB_SIZE);
  i = 0;

  drcAttribs[i++] = 0.0f;                      drcAttribs[i++] = 0.0f;
  drcAttribs[i++] = 0.0f;                      drcAttribs[i++] = 0.0f;

  drcAttribs[i++] = (float) cb->surface.width; drcAttribs[i++] = 0.0f;
  drcAttribs[i++] = 1.0f;                      drcAttribs[i++] = 0.0f;

  drcAttribs[i++] = (float) cb->surface.width; drcAttribs[i++] = (float) cb->surface.height;
  drcAttribs[i++] = 1.0f;                      drcAttribs[i++] = 1.0f;

  drcAttribs[i++] = 0.0f;                      drcAttribs[i++] = (float) cb->surface.height;
  drcAttribs[i++] = 0.0f;                      drcAttribs[i++] = 1.0f;
  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, drcAttribs, ATTRIB_SIZE);
}

// Caller holds queueMutex.
static yuv_texture_t* take_oldest(void)
{
  yuv_texture_t* tex = queued[0];
  for (unsigned i = 1; i < readyCount; ++i)
    queued[i - 1] = queued[i];
  --readyCount;
  return tex;
}

yuv_texture_t* wiiu_acquire_texture(yuv_texture_t* pool)
{
  OSFastMutex_Lock(&queueMutex);
  for (unsigned offset = 0; offset < NUM_BUFFERS; ++offset) {
    unsigned i = (nextTexture + offset) % NUM_BUFFERS;
    if (!pool[i].in_use) {
      nextTexture = (i + 1) % NUM_BUFFERS;
      pool[i].in_use = true;
      OSFastMutex_Unlock(&queueMutex);
      return &pool[i];
    }
  }

  // Never wait on the renderer or overwrite its current texture. A completed
  // frame may be skipped here without breaking H.264 reference decoding.
  yuv_texture_t* tex = readyCount ? take_oldest() : NULL;
  OSFastMutex_Unlock(&queueMutex);
  if (tex)
    metrics_drop(1);
  return tex;
}

void wiiu_release_texture(yuv_texture_t* tex)
{
  OSFastMutex_Lock(&queueMutex);
  tex->in_use = false;
  OSFastMutex_Unlock(&queueMutex);
}

void wiiu_queue_frame(yuv_texture_t* tex)
{
  unsigned dropped = 0;
  OSFastMutex_Lock(&queueMutex);
  // Keep the FIFO bounded even when the renderer is completely stalled.
  unsigned maxReady = media_config.latest_frame ? 1 : NUM_BUFFERS - 1;
  while (readyCount >= maxReady) {
    take_oldest()->in_use = false;
    ++dropped;
  }
  tex->queued_us = metrics_us();
  unsigned changed = 0;
  if (wiiu_display_age_ms == -1 && !media_config.latest_frame) {
    unsigned previous = cadence.budget_us;
    unsigned budget = delivery_observe(&cadence, tex->queued_us);
    if (previous != budget) changed = budget;
  }
  queued[readyCount++] = tex;
  OSFastMutex_Unlock(&queueMutex);
  OSSignalEvent(&frameReady);
  if (changed) metrics_event("delivery_budget_us", (int)changed);
  if (dropped)
    metrics_drop(dropped);
}

static void draw_video(yuv_texture_t* tex, bool drc, const float *uniforms, bool hud, int filter)
{
  GX2SetPixelTexture(&tex->yTex, 0);
  GX2SetPixelTexture(&tex->uvTex, 1);
  GX2SetPixelSampler(&screenSamp, 0);
  bool adaptive = filter == 2 && gatedShader;
  GX2SetPixelSampler(filter == 1 || adaptive ? &uvLinear : &screenSamp, 1);
  GX2SetFetchShader(&shaderGroup.fetchShader);
  GX2SetVertexShader(shaderGroup.vertexShader);
  GX2SetPixelShader(adaptive ? gatedShader : shaderGroup.pixelShader);
  GX2SetVertexUniformReg(0, 2, drc ? drcScreenSize : tvScreenSize);
  GX2SetPixelUniformReg(0, 8, uniforms);
  if (adaptive) {
    float w = tex->uvTex.surface.width, h = tex->uvTex.surface.height;
    const float gate[8] = {w,h,1.0f/w,1.0f/h,255.0f/32.0f,1.0f,0.5f,0.5f};
    GX2SetPixelUniformReg(8, 8, gate);
  }
  GX2SetAttribBuffer(0, ATTRIB_SIZE, ATTRIB_STRIDE, drc ? drcAttribs : tvAttribs);
  GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, 4, 0, 1);
  if (hud) metrics_draw(drc);
}

void wiiu_stream_draw(void)
{
  OSFastMutex_Lock(&queueMutex);
  bool haveFrame = readyCount != 0;
  OSFastMutex_Unlock(&queueMutex);
  struct quick_frame ui = quick_prepare_frame();
  // Never label the point fallback as a measured gated sample.
  if ((ui.lab == 5 || ui.lab == 27) && !gatedShader) ui.panel = false;
  // A static chart can stop generating video. Keep the last complete
  // scanout until the next real frame instead of drawing a badge on black.
  // Local controls leave lab mode and can still recover a stalled session.
  // An empty queue between two normal frames is not a stall. Preserve the
  // previous scanout unless the video really stopped for over 100 ms.
  if (!haveFrame && ui.panel && !ui.lab && metrics_us() - last_video > 100000) {
    // Allow local disconnects even when the host has stopped sending frames.
    WHBGfxBeginRender();
    if (!media_config.gamepad_only) {
      WHBGfxBeginRenderTV();
      WHBGfxClearColor(GX2_CLEAR_COLOR);
      Font_Draw();
      WHBGfxFinishRenderTV();
    }
    WHBGfxBeginRenderDRC();
    WHBGfxClearColor(GX2_CLEAR_COLOR);
    Font_Draw();
    WHBGfxFinishRenderDRC();
    WHBGfxFinishRender();
    return;
  }
  if (!haveFrame) {
    // Don't spin an entire CPU core while the network is idle. Bound the wait
    // so ProcUI, disconnects and the HOME shortcut remain responsive.
    OSWaitEventWithTimeout(&frameReady, OSMillisecondsToTicks(4));
    return;
  }

  uint64_t begin = metrics_us();
  WHBGfxBeginRender();
  uint64_t ready = metrics_us();
  // Choose only after waiting for the flip. Always retain a drawable frame.
  // Expiry applies to decoded surfaces only and never skips H.264 references.
  OSFastMutex_Lock(&queueMutex);
  uint64_t pick = metrics_us();
  unsigned stale = 0;
  unsigned budget = wiiu_display_age_ms == -1 ? cadence.budget_us :
                    (unsigned)wiiu_display_age_ms * 1000u;
  while (budget && readyCount > 1 && pick >= queued[0]->queued_us &&
         pick - queued[0]->queued_us > budget) {
    take_oldest()->in_use = false;
    ++stale;
  }
  yuv_texture_t* tex = take_oldest();
  uint64_t held = pick >= tex->queued_us ? pick - tex->queued_us : 0;
  OSFastMutex_Unlock(&queueMutex);
  if (stale) metrics_drop(stale);

  // Resolve once for both displays. Legacy always reproduces point sampling.
  int filter = ui.legacy ? 0 : ui.chroma ? (ui.chroma > 0 ? 2 : 0) :
               media_config.color.levels == VIDEO_LEVELS_LEGACY ? 0 : media_config.color.chroma_filter;
  const float *uniforms = ui.legacy ? video_legacy_uniforms : tex->color_uniforms;
  float override_regs[8];
  // Render-only overrides. Decoder metadata and subsequent frames stay intact.
  if (ui.lab>=3 && ui.lab<=5) filter=ui.lab-3;
  if (ui.lab>=25 && ui.lab<=27) filter=ui.lab-25;
  if (ui.lab>=6 && ui.lab<=9) {
    video_color_uniforms((video_color_t){
      .levels=ui.lab>=8 ? VIDEO_LEVELS_FULL : VIDEO_LEVELS_LIMITED,
      .matrix=ui.lab%2 ? VIDEO_MATRIX_709 : VIDEO_MATRIX_601}, override_regs);
    uniforms=override_regs;
  }
  if (!media_config.gamepad_only || tvClears) {
    WHBGfxBeginRenderTV();
    WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    if (!media_config.gamepad_only) {
      draw_video(tex, false, uniforms, ui.hud, filter);
      if (ui.panel) Font_Draw();
    } else
      --tvClears; // Blank stale menu contents on all scan buffers once.
    WHBGfxFinishRenderTV();
  }

  WHBGfxBeginRenderDRC();
  WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  draw_video(tex, true, uniforms, ui.hud, filter);
  if (ui.panel) Font_Draw();
  WHBGfxFinishRenderDRC();
  WHBGfxFinishRender();
  uint32_t number = tex->frame_number;
  wiiu_release_texture(tex);
  last_video = metrics_us();
  metrics_present(number, begin, ready, held > INT32_MAX ? INT32_MAX : (uint32_t)held, stale);
}

void wiiu_stream_fini(void)
{
  free(tvAttribs);
  free(drcAttribs);
  if (gatedShader) WHBGfxFreePixelShader(gatedShader);
  gatedShader = NULL;
  WHBGfxFreeShaderGroup(&shaderGroup);
}

void wiiu_setup_renderstate(void)
{
  WHBGfxBeginRenderTV();
  GX2SetColorControl(GX2_LOGIC_OP_COPY, 0xFF, FALSE, TRUE);
  GX2SetBlendControl(GX2_RENDER_TARGET_0,
    GX2_BLEND_MODE_SRC_ALPHA, GX2_BLEND_MODE_INV_SRC_ALPHA,
    GX2_BLEND_COMBINE_MODE_ADD,
    TRUE,
    GX2_BLEND_MODE_ONE, GX2_BLEND_MODE_INV_SRC_ALPHA,
    GX2_BLEND_COMBINE_MODE_ADD
  );
  GX2SetDepthOnlyControl(FALSE, FALSE, GX2_COMPARE_FUNC_ALWAYS);
  WHBGfxBeginRenderDRC();
  GX2SetColorControl(GX2_LOGIC_OP_COPY, 0xFF, FALSE, TRUE);
  GX2SetBlendControl(GX2_RENDER_TARGET_0,
    GX2_BLEND_MODE_SRC_ALPHA, GX2_BLEND_MODE_INV_SRC_ALPHA,
    GX2_BLEND_COMBINE_MODE_ADD,
    TRUE,
    GX2_BLEND_MODE_ONE, GX2_BLEND_MODE_INV_SRC_ALPHA,
    GX2_BLEND_COMBINE_MODE_ADD
  );
  GX2SetDepthOnlyControl(FALSE, FALSE, GX2_COMPARE_FUNC_ALWAYS);
}

// Serialized display tests include WHB synchronization. No menu, HUD or audio.
unsigned bench_tv_height(void)
{
  return WHBGfxGetTVColourBuffer()->surface.height;
}

void bench_draw(void *texture, unsigned phase)
{
  yuv_texture_t *tex = texture;
  WHBGfxBeginRender();
  WHBGfxBeginRenderTV();
  WHBGfxClearColor(0,0,0,1);
  draw_video(tex,false,tex->color_uniforms,false,0);
  if (phase==1) {
    // Render to the back buffer and fence it without copying to scanout.
    GX2Flush();
    GX2DrawDone();
    return;
  }
  WHBGfxFinishRenderTV();
  if (phase==3) {
    WHBGfxBeginRenderDRC();
    WHBGfxClearColor(0,0,0,1);
    draw_video(tex,true,tex->color_uniforms,false,0);
    WHBGfxFinishRenderDRC();
  }
  WHBGfxFinishRender();
}
