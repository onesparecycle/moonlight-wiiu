// SPDX-License-Identifier: GPL-3.0-or-later
#include "video_color.h"
#include <Limelight.h>
#include <string.h>

// Original WarpU shader, including the half-code offset. Also used for preview.
const float video_legacy_uniforms[8] = {
  0.0f, 0.5f, 1.0f, 0.0f, 1.13983f, 2.03211f, -0.39465f, -0.58060f,
};

video_color_t video_color_resolve(const video_color_config_t *config,
                                  int full_range_flag, int matrix_coefficients)
{
  if (config->levels == VIDEO_LEVELS_LEGACY)
    return (video_color_t){VIDEO_LEVELS_LEGACY, VIDEO_MATRIX_AUTO,
                           VIDEO_SOURCE_OVERRIDE, VIDEO_SOURCE_OVERRIDE};

  // Steam has no Moonlight encoder request. Keep the old unscaled Y when
  // only the matrix is known, and use BT.601 when only levels are known.
  video_color_t color = {
    .levels = config->steam || config->requested_range == COLOR_RANGE_FULL
              ? VIDEO_LEVELS_FULL : VIDEO_LEVELS_LIMITED,
    .matrix = !config->steam && config->requested_space == COLORSPACE_REC_709
              ? VIDEO_MATRIX_709 : VIDEO_MATRIX_601,
    .levels_source = config->steam ? VIDEO_SOURCE_STEAM : VIDEO_SOURCE_REQUEST,
    .matrix_source = config->steam ? VIDEO_SOURCE_STEAM : VIDEO_SOURCE_REQUEST,
  };
  // Steam EStreamColorspace 1..4 carries SDR matrix and levels together.
  // Never interpret HDR10 (5) or an unknown value as confirmed SDR.
  if (config->steam && config->steam_space >= 1 && config->steam_space <= 4) {
    color.levels = config->steam_space % 2 ? VIDEO_LEVELS_LIMITED : VIDEO_LEVELS_FULL;
    color.matrix = config->steam_space <= 2 ? VIDEO_MATRIX_601 : VIDEO_MATRIX_709;
    color.levels_source = color.matrix_source = VIDEO_SOURCE_START;
  }
  if (config->levels == VIDEO_LEVELS_LIMITED || config->levels == VIDEO_LEVELS_FULL) {
    color.levels = config->levels;
    color.levels_source = VIDEO_SOURCE_OVERRIDE;
  } else if (full_range_flag == 0 || full_range_flag == 1) {
    color.levels = full_range_flag ? VIDEO_LEVELS_FULL : VIDEO_LEVELS_LIMITED;
    color.levels_source = VIDEO_SOURCE_VUI;
  }

  if (config->matrix == VIDEO_MATRIX_601 || config->matrix == VIDEO_MATRIX_709) {
    color.matrix = config->matrix;
    color.matrix_source = VIDEO_SOURCE_OVERRIDE;
  } else if (matrix_coefficients == 1 || matrix_coefficients == 5 || matrix_coefficients == 6) {
    // Both BT.470 BG (5) and SMPTE 170M (6) use BT.601 luma weights.
    color.matrix = matrix_coefficients == 1 ? VIDEO_MATRIX_709 : VIDEO_MATRIX_601;
    color.matrix_source = VIDEO_SOURCE_VUI;
  }

  if (color.levels_source == VIDEO_SOURCE_STEAM && color.matrix_source == VIDEO_SOURCE_STEAM) {
    color.levels = VIDEO_LEVELS_LEGACY;
    color.matrix = VIDEO_MATRIX_AUTO;
  }
  return color;
}

// Decoder callbacks may omit VUI between sequence headers. Inherit each
// field independently, never across sessions or over explicit unsupported data.
video_color_t video_color_follow(const video_color_config_t *config,
                                 int range, int matrix, video_color_t previous)
{
  bool keep_range = range == -1 && (previous.levels_source == VIDEO_SOURCE_VUI ||
                                   previous.levels_source == VIDEO_SOURCE_HELD);
  bool keep_matrix = matrix == -1 && (previous.matrix_source == VIDEO_SOURCE_VUI ||
                                     previous.matrix_source == VIDEO_SOURCE_HELD);
  if (keep_range) range = previous.levels == VIDEO_LEVELS_FULL;
  if (keep_matrix) matrix = previous.matrix == VIDEO_MATRIX_709 ? 1 : 6;
  video_color_t c = video_color_resolve(config,range,matrix);
  if (keep_range && c.levels_source == VIDEO_SOURCE_VUI) c.levels_source = VIDEO_SOURCE_HELD;
  if (keep_matrix && c.matrix_source == VIDEO_SOURCE_VUI) c.matrix_source = VIDEO_SOURCE_HELD;
  return c;
}

void video_color_uniforms(video_color_t color, float regs[8])
{
  if (color.levels == VIDEO_LEVELS_LEGACY) {
    memcpy(regs, video_legacy_uniforms, sizeof video_legacy_uniforms);
    return;
  }

  // NV12 UNORM samples are code / 255. Limited Y spans 16..235 and Cb/Cr
  // span 16..240. Expand each once, with chroma scaling folded into C1.
  const bool limited = color.levels == VIDEO_LEVELS_LIMITED;
  const float chroma = limited ? 255.0f / 224.0f : 1.0f;
  const float kr = color.matrix == VIDEO_MATRIX_709 ? 0.2126f : 0.299f;
  const float kb = color.matrix == VIDEO_MATRIX_709 ? 0.0722f : 0.114f;
  const float kg = 1.0f - kr - kb;
  regs[0] = limited ? 16.0f / 255.0f : 0.0f;
  regs[1] = 128.0f / 255.0f;
  regs[2] = limited ? 255.0f / 219.0f : 1.0f;
  regs[3] = 0.0f;
  regs[4] = 2.0f * (1.0f - kr) * chroma;
  regs[5] = 2.0f * (1.0f - kb) * chroma;
  regs[6] = -kb * regs[5] / kg;
  regs[7] = -kr * regs[4] / kg;
}
