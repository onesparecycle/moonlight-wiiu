// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>

enum { VIDEO_LEVELS_AUTO, VIDEO_LEVELS_LIMITED, VIDEO_LEVELS_FULL, VIDEO_LEVELS_LEGACY };
enum { VIDEO_MATRIX_AUTO, VIDEO_MATRIX_601, VIDEO_MATRIX_709 };
enum { VIDEO_SOURCE_REQUEST, VIDEO_SOURCE_VUI, VIDEO_SOURCE_OVERRIDE, VIDEO_SOURCE_STEAM, VIDEO_SOURCE_HELD, VIDEO_SOURCE_START };

typedef struct {
  int requested_range, requested_space; // Moonlight encoder settings, ignored for Steam
  int levels, matrix;                    // Local display overrides
  bool chroma_linear; // Bilinear UV only. Luma stays point sampled.
  bool steam;
  unsigned steam_space, steam_generation;
} video_color_config_t;

typedef struct {
  int levels, matrix;
  int levels_source, matrix_source;
} video_color_t;

// H.264 VUI fields use -1 for absent. Unsupported values also fall back.
video_color_t video_color_resolve(const video_color_config_t *config,
                                  int full_range_flag, int matrix_coefficients);

video_color_t video_color_follow(const video_color_config_t *config,
                                 int range, int matrix, video_color_t previous);

// Two consecutive vec4 registers in display.psh.
extern const float video_legacy_uniforms[8];
void video_color_uniforms(video_color_t color, float regs[8]);
