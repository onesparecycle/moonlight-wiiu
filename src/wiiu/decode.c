#include "wiiu.h"

#include "metrics.h"
#include "decoder_lab.h"

#include <wut.h>
#include <h264/decode.h>
#include <gx2/utils.h>
#include <gx2/mem.h>

#include <unistd.h>
#include <stdbool.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

// memory requirement for the maximum supported level (level 42)
#define H264_MEM_REQUIREMENT (0x2200000 + 0x3ff + 0x480000)
#define H264_MEM_ALIGNMENT 0x400
#define H264_FRAME_SIZE(w, h) (((w) * (h) * 3) >> 1)
#define H264_FRAME_PITCH(w) (((w) + 0xff) & ~0xff)
#define H264_FRAME_HEIGHT(h) (((h) + 0xf) & ~0xf)

#define DECODER_BUFFER_SIZE (512 * 1024)

static unsigned *bench_timer;
static void **bench_output;
static yuv_texture_t textures[NUM_BUFFERS];

static void* decoder;
static uint8_t* decodebuffer;
static bool opened, begun;

int wiiu_backlog_ms;
static unsigned late_streak;
static uint64_t cooldown_until;
static bool logged_layout;
static video_color_t last_color;
static unsigned last_generation;
enum { PRIMARIES, TRANSFER, CHROMA_TOP, CHROMA_BOTTOM, SIGNAL_FIELDS };
static int last_signal[SIGNAL_FIELDS];
static const char *const signal_names[] = {
  "vui_primaries", "vui_transfer", "chroma_top", "chroma_bottom"
};
static float color_uniforms[8];
static struct {
  int calls, count, width, height, pitch, status;
  int full_range_flag, matrix_coefficients;
  int signal[SIGNAL_FIELDS];
  void *image;
} picture;

// OUTPUT_PER_FRAME is required below. The SDK owns result pointers and may
// recycle them immediately on return, so copy only the fields we consume.
static void frame_callback(H264DecodeOutput *output)
{
  ++picture.calls;
  picture.count = output ? output->frameCount : -1;
  if (!output || output->frameCount != 1 || !output->decodeResults ||
      !output->decodeResults[0]) return;
  const H264DecodeResult *result = output->decodeResults[0];
  picture.image = result->framebuffer;
  picture.width = result->width;
  picture.height = result->height;
  picture.pitch = result->nextLine;
  picture.status = result->status;
  picture.full_range_flag = picture.matrix_coefficients = -1;
  for (int i=0; i<SIGNAL_FIELDS; ++i) picture.signal[i] = -1;
  if (result->vui_parameters_present_flag == 1 && result->vui_parameters) {
    const H264DecodedVuiParameters *vui = result->vui_parameters;
    if (vui->chroma_loc_info_present_flag == 1) {
      picture.signal[CHROMA_TOP] = vui->chroma_sample_loc_type_top_field;
      picture.signal[CHROMA_BOTTOM] = vui->chroma_sample_loc_type_bottom_field;
    }
    if (vui->video_signal_type_present_flag == 1) {
      picture.full_range_flag = vui->video_full_range_flag;
      if (vui->colour_description_present_flag == 1) {
        picture.matrix_coefficients = vui->matrix_coefficients;
        picture.signal[PRIMARIES] = vui->colour_primaries;
        picture.signal[TRANSFER] = vui->transfer_characteristics;
      }
    }
  }
}

// A queued picture may outlive a change of VUI. Keep its constants with
// the surface, and recompute them only when the conversion changes.
static void snapshot_color(yuv_texture_t *completed)
{
  video_color_config_t cfg = media_config.color;
  if (cfg.steam) {
    cfg.steam_space = completed->steam_space;
    if (completed->steam_generation != last_generation) {
      last_generation = completed->steam_generation;
      last_color = (video_color_t){0};
      metrics_event("steam_space", cfg.steam_space);
    }
  }
  // Observe signalled values only. These fields do not trigger tone mapping.
  for (int i=0; i<SIGNAL_FIELDS; ++i) {
    if (!last_color.levels) last_signal[i] = -1;
    if (picture.signal[i] >= 0 && picture.signal[i] != last_signal[i]) {
      last_signal[i] = picture.signal[i];
      metrics_event(signal_names[i], last_signal[i]);
    }
  }
  video_color_t color = video_color_follow(&cfg, picture.full_range_flag,
                                           picture.matrix_coefficients, last_color);
  if (color.levels != last_color.levels || color.matrix != last_color.matrix)
    video_color_uniforms(color, color_uniforms);
  if (color.levels != last_color.levels || color.levels_source != last_color.levels_source) {
    metrics_event("effective_levels", color.levels);
    metrics_event("levels_source", color.levels_source);
  }
  if (!last_color.levels || color.matrix != last_color.matrix ||
      color.matrix_source != last_color.matrix_source) {
    metrics_event("effective_matrix", color.matrix);
    metrics_event("matrix_source", color.matrix_source);
  }
  last_color = color;
  memcpy(completed->color_uniforms, color_uniforms, sizeof color_uniforms);
}

// Only one destination may stay pending. Leave space for a frame held by
// the renderer and for the next Execute. Flush before returning any destination
// whose ownership is uncertain to the free pool.
static yuv_texture_t *delayed;
static void discard_pending(yuv_texture_t *current)
{
  if (!delayed && !current) return;
  H264DECFlush(decoder);
  if (current) wiiu_release_texture(current);
  if (delayed) wiiu_release_texture(delayed);
  delayed = NULL;
}

static bool confirmed_picture(const GX2Texture *y)
{
  if (picture.calls != 1 || !picture.image || picture.image != y->surface.image)
    return false;
  if (!logged_layout) {
    metrics_event("output_width", picture.width);
    metrics_event("output_height", picture.height);
    metrics_event("output_stride", picture.pitch);
    metrics_event("output_status", picture.status);
    metrics_event("gx2_pitch", y->surface.pitch);
    logged_layout = true;
  }
  // Accept both visible and macroblock-rounded sizes. Some decoders
  // leave nextLine unset. Do not treat status as a boolean error code.
  return picture.width >= (int)y->surface.width &&
         picture.width <= (int)((y->surface.width + 15u) & ~15u) &&
         picture.height > (int)y->surface.height - 16 &&
         picture.height <= (int)y->surface.height &&
         (!picture.pitch || picture.pitch == (int)y->surface.pitch);
}

static bool should_resync(PDECODE_UNIT du, uint64_t now)
{
  if (!wiiu_backlog_ms || du->frameType != FRAME_TYPE_PFRAME ||
      now < cooldown_until || !du->enqueueTimeMs || now < du->enqueueTimeMs ||
      now - du->enqueueTimeMs < (unsigned)wiiu_backlog_ms ||
      LiGetPendingVideoFrames() < 2) {
    late_streak = 0;
    return false;
  }
  if (++late_streak < 3) return false;
  late_streak = 0;
  cooldown_until = now + 1000;
  return true;
}

static bool createYUVTextures(GX2Texture* yPlane, GX2Texture* uvPlane, uint32_t width, uint32_t height)
{
  memset(yPlane, 0, sizeof(GX2Texture));
  memset(uvPlane, 0, sizeof(GX2Texture));

  // make sure the height is aligned properly for the output
  height = H264_FRAME_HEIGHT(height);

  // create Y texture
  yPlane->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  yPlane->surface.use = GX2_SURFACE_USE_TEXTURE;
  yPlane->surface.format = GX2_SURFACE_FORMAT_UNORM_R8;
  yPlane->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  yPlane->surface.depth = 1;
  yPlane->surface.width = width;
  yPlane->surface.height = height;
  yPlane->surface.mipLevels = 1;
  yPlane->viewNumSlices = 1;
  yPlane->viewNumMips = 1;
  yPlane->compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_0, GX2_SQ_SEL_0, GX2_SQ_SEL_1);
  GX2CalcSurfaceSizeAndAlignment(&yPlane->surface);
  GX2InitTextureRegs(yPlane);

  // create UV texture
  uvPlane->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
  uvPlane->surface.use = GX2_SURFACE_USE_TEXTURE;
  uvPlane->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8;
  uvPlane->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
  uvPlane->surface.depth = 1;
  uvPlane->surface.width = width / 2;
  uvPlane->surface.height = height / 2;
  uvPlane->surface.mipLevels = 1;
  uvPlane->viewNumSlices = 1;
  uvPlane->viewNumMips = 1;
  uvPlane->compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_0, GX2_SQ_SEL_1);
  GX2CalcSurfaceSizeAndAlignment(&uvPlane->surface);
  GX2InitTextureRegs(uvPlane);

  uint32_t size = H264_FRAME_SIZE(H264_FRAME_PITCH(width), height);
  if (yPlane->surface.pitch != H264_FRAME_PITCH(width) ||
      uvPlane->surface.pitch * 2 != yPlane->surface.pitch ||
      yPlane->surface.imageSize != yPlane->surface.pitch * height ||
      yPlane->surface.imageSize + uvPlane->surface.imageSize > size)
    return false;
  yPlane->surface.image = memalign(H264_MEM_ALIGNMENT, size);
  if (!yPlane->surface.image)
    return false;

  GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, yPlane->surface.image, size);
  uvPlane->surface.image = (uint8_t*)yPlane->surface.image + yPlane->surface.imageSize;
  return true;
}

static void wiiu_decoder_cleanup(void) {
  if (begun) {
    H264DECFlush(decoder);
    H264DECEnd(decoder);
    begun = false;
  }
  if (opened) {
    H264DECClose(decoder);
    opened = false;
  }
  free(decoder);
  decoder = NULL;
  free(decodebuffer);
  decodebuffer = NULL;

  for (int i = 0; i < NUM_BUFFERS; i++)
    free(textures[i].yTex.surface.image);
  memset(textures, 0, sizeof(textures));
}

static int wiiu_decoder_setup(int videoFormat, int width, int height, int redrawRate, void* context, int drFlags) {
  if (videoFormat != VIDEO_FORMAT_H264 || width < 2 || width > 2800 ||
      height < 2 || height > 1408 || ((width | height) & 1)) {
    metrics_event("invalid_video_mode", videoFormat);
    return -1;
  }

  wiiu_reset_frames();
  cooldown_until = late_streak = 0;
  logged_layout = false;
  last_color = (video_color_t){0};
  last_generation = 0;
  delayed = NULL;
  int res = -1;
  decoder = memalign(H264_MEM_ALIGNMENT, H264_MEM_REQUIREMENT);
  decodebuffer = memalign(H264_MEM_ALIGNMENT, DECODER_BUFFER_SIZE + 64);
  if (!decoder || !decodebuffer)
    goto failed;

  res = H264DECCheckMemSegmentation(decoder, H264_MEM_REQUIREMENT);
  if (res != 0)
    goto failed;
  res = H264DECInitParam(H264_MEM_REQUIREMENT, decoder);
  if (res != 0)
    goto failed;
  res = H264DECSetParam_FPTR_OUTPUT(decoder, frame_callback);
  if (res != 0)
    goto failed;
  res = H264DECSetParam_OUTPUT_PER_FRAME(decoder, 1);
  if (res != 0)
    goto failed;
  res = H264DECOpen(decoder);
  if (res != 0)
    goto failed;
  opened = true;
  res = H264DECBegin(decoder);
  if (res != 0)
    goto failed;
  begun = true;

  for (int i = 0; i < NUM_BUFFERS; i++) {
    if (!createYUVTextures(&textures[i].yTex, &textures[i].uvTex, width, height)) {
      res = -2;
      goto failed;
    }
    res = H264DECCheckMemSegmentation(textures[i].yTex.surface.image,
                    H264_FRAME_SIZE(H264_FRAME_PITCH(width), H264_FRAME_HEIGHT(height)));
    if (res != 0)
      goto failed;
  }

  metrics_event("decode_capacity_bytes", DECODER_BUFFER_SIZE);
  metrics_event("gamepad_only", media_config.gamepad_only);
  metrics_event("latest_frame", media_config.latest_frame);
  metrics_event("display_age_ms", wiiu_display_age_ms);
  metrics_event("video_levels", media_config.color.levels);
  metrics_event("chroma_filter", media_config.color.chroma_filter);
  metrics_event("video_matrix", media_config.color.matrix);
  return 0;

failed:
  metrics_event("decoder_setup_error", res);
  wiiu_decoder_cleanup();
  return -1;
}

static int wiiu_decoder_submit_decode_unit(PDECODE_UNIT du) {
  uint64_t start_ms = LiGetMillis();
  uint64_t start_us = metrics_us();
  if (du->fullLength > DECODER_BUFFER_SIZE) {
    // A discarded reference frame invalidates inter-frame dependencies.
    discard_pending(NULL);
    metrics_decode(du, start_ms, start_us, 1);
    return DR_NEED_IDR;
  }

  if (should_resync(du, start_ms)) {
    // Let common-c flush its queue and recover references at the next IDR.
    discard_pending(NULL);
    metrics_decode(du, start_ms, start_us, 3);
    return DR_NEED_IDR;
  }
  int length = 0;
  for (PLENTRY entry = du->bufferList; entry; entry = entry->next) {
    if (entry->length <= 0 || !entry->data || entry->length > DECODER_BUFFER_SIZE - length)
      goto bad_length;
    memcpy(decodebuffer + length, entry->data, entry->length);
    length += entry->length;
  }
  if (length == 0 || length != du->fullLength)
    goto bad_length;
  memset(decodebuffer + length, 0, 64);

  int res = H264DECSetBitstream(decoder, decodebuffer, length, 0);
  if (res != 0) {
    metrics_event("h264_set_bitstream", res);
    goto failed;
  }

  yuv_texture_t* tex = wiiu_acquire_texture(textures);
  if (!tex) {
    metrics_event("no_free_texture", 1);
    goto failed;
  }
  memset(&picture, 0, sizeof picture);
  uint64_t before = bench_timer ? metrics_us() : 0;
  res = H264DECExecute(decoder, tex->yTex.surface.image);
  if (bench_timer) *bench_timer = metrics_us() - before;
  // Some successful executions return a low-byte status. Treat known
  // malformed parameter sets and slice headers as recoverable decoder errors.
  if ((res & ~0xff) != 0 || res == H264_ERROR_INVALID_PPS ||
      res == H264_ERROR_INVALID_SPS || res == H264_ERROR_INVALID_SLICEHEADER) {
    discard_pending(tex);
    metrics_event("h264_execute", res);
    goto failed;
  }

  tex->steam_generation = media_config.color.steam_generation;
  tex->steam_space = media_config.color.steam_space;
  tex->frame_number = du->frameNumber;
  if (!delayed && (!picture.calls || (picture.calls == 1 && picture.count == 0))) {
    delayed = tex;
    metrics_decode(du, start_ms, start_us, 4);
    return DR_OK;
  }
  yuv_texture_t *completed = delayed ? delayed : tex;
  if (!confirmed_picture(&completed->yTex)) {
    discard_pending(tex);
    metrics_event("unconfirmed_output", picture.calls);
    goto failed;
  }
  delayed = delayed ? tex : NULL;
  snapshot_color(completed);
  metrics_decode(du, start_ms, start_us, 0);
  if (bench_output) *bench_output = completed;
  else wiiu_queue_frame(completed);
  return DR_OK;

bad_length:
  metrics_event("invalid_bitstream_length", length);
failed:
  discard_pending(NULL);
  metrics_decode(du, start_ms, start_us, 2);
  return DR_NEED_IDR;
}

DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu = {
  .setup = wiiu_decoder_setup,
  .cleanup = wiiu_decoder_cleanup,
  .submitDecodeUnit = wiiu_decoder_submit_decode_unit,
  .capabilities = 0,
};

// Only called by the local lab with no streaming session or worker active.
// Return the confirmed image to the caller, bypassing the presentation queue.
int bench_submit(char *data, int length, int number, unsigned *execute_us,
                 void **out, unsigned *output_id)
{
  LENTRY entry = {.length=length,.data=data};
  DECODE_UNIT du = {.bufferList=&entry,.fullLength=length,.frameNumber=number};
  *out = NULL;
  bench_timer = execute_us;
  bench_output = out;
  int rc = wiiu_decoder_submit_decode_unit(&du);
  bench_timer = NULL;
  bench_output = NULL;
  // The framebuffer confirmed by frame_callback can belong to the preceding
  // submission. Copy its identity before the lab releases the surface.
  const yuv_texture_t *completed = *out;
  *output_id = completed ? completed->frame_number : 0;
  return rc;
}
