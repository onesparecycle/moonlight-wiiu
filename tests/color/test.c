// SPDX-License-Identifier: GPL-3.0-or-later
#include "video_color.h"
#include <Limelight.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>

#ifdef NDEBUG
#error Enable assertions for this test
#endif

typedef struct { float x, y, z, w; } vec4;

static vec4 convert(const float regs[8], int y, int cb, int cr)
{
  const vec4 C0 = {regs[0], regs[1], regs[2], regs[3]};
  const vec4 C1 = {regs[4], regs[5], regs[6], regs[7]};
  vec4 R0, R1 = {y / 255.0f, cb / 255.0f, cr / 255.0f, 0.0f};
  #include "alu.inc"
  return R0;
}

static int unorm(float f)
{
  return (int)lroundf(255.0f * fminf(1.0f, fmaxf(0.0f, f)));
}

static void test_pixels(void)
{
  // Fixed reference RGB bytes, in limited 601/709, then full 601/709 order.
  static const struct { int y, cb, cr, rgb[4][3]; } samples[] = {
    {82, 90, 240,  {{255, 1, 0}, {255, 25, 0}, {239, 15, 15}, {255, 37, 11}}},
    {145, 54, 34,  {{0, 255, 1}, {0, 216, 0}, {13, 238, 14}, {0, 203, 8}}},
    {41, 240, 110, {{0, 0, 255}, {0, 15, 255}, {16, 15, 239}, {13, 28, 249}}},
    {128, 16, 240, {{255, 83, 0}, {255, 95, 0}, {255, 87, 0}, {255, 97, 0}}},
    {157, 177, 73, {{76, 190, 255}, {66, 183, 255}, {80, 179, 244}, {70, 174, 248}}},
  };
  float regs[8];
  for (int i = 0; i < 4; ++i) {
    const bool full = i >= 2;
    const video_color_config_t request = {
      .requested_range = full ? COLOR_RANGE_FULL : COLOR_RANGE_LIMITED,
      .requested_space = i % 2 ? COLORSPACE_REC_709 : COLORSPACE_REC_601,
    };
    video_color_uniforms(video_color_resolve(&request, -1, -1), regs);
    for (int y = 0; y <= 255; ++y) {
      vec4 rgb = convert(regs, y, 128, 128);
      float expected = full ? y / 255.0f : (y - 16) / 219.0f;
      assert(fabsf(rgb.x - expected) < 1e-6f && rgb.x == rgb.y && rgb.x == rgb.z);
    }
    for (unsigned j = 0; j < sizeof samples / sizeof samples[0]; ++j) {
      vec4 rgb = convert(regs, samples[j].y, samples[j].cb, samples[j].cr);
      const int *ref = samples[j].rgb[i];
      assert(unorm(rgb.x) == ref[0] && unorm(rgb.y) == ref[1] && unorm(rgb.z) == ref[2]);
    }
  }

  video_color_uniforms((video_color_t){.levels = VIDEO_LEVELS_LEGACY}, regs);
  vec4 legacy = convert(regs, 82, 90, 240);
  float y = 82 / 255.0f, u = 90 / 255.0f - 0.5f, v = 240 / 255.0f - 0.5f;
  assert(fabsf(legacy.x - (y + 1.13983f * v)) < 1e-6f);
  assert(fabsf(legacy.y - (y - 0.39465f * u - 0.58060f * v)) < 1e-6f);
  assert(fabsf(legacy.z - (y + 2.03211f * u)) < 1e-6f);
}

static void test_selection(void)
{
  video_color_config_t cfg = {.requested_range = COLOR_RANGE_FULL, .requested_space = COLORSPACE_REC_709};
  video_color_t c = video_color_resolve(&cfg, 0, 5);
  assert(c.levels == VIDEO_LEVELS_LIMITED && c.matrix == VIDEO_MATRIX_601);
  assert(c.levels_source == VIDEO_SOURCE_VUI && c.matrix_source == VIDEO_SOURCE_VUI);
  c = video_color_resolve(&cfg, 255, 6);
  assert(c.levels == VIDEO_LEVELS_FULL && c.matrix == VIDEO_MATRIX_601);
  assert(c.levels_source == VIDEO_SOURCE_REQUEST && c.matrix_source == VIDEO_SOURCE_VUI);
  c = video_color_resolve(&cfg, 0, 2);
  assert(c.levels == VIDEO_LEVELS_LIMITED && c.matrix == VIDEO_MATRIX_709);
  assert(c.levels_source == VIDEO_SOURCE_VUI && c.matrix_source == VIDEO_SOURCE_REQUEST);

  cfg.levels = VIDEO_LEVELS_LIMITED;
  c = video_color_resolve(&cfg, 1, 1);
  assert(c.levels == VIDEO_LEVELS_LIMITED && c.matrix == VIDEO_MATRIX_709);
  assert(c.levels_source == VIDEO_SOURCE_OVERRIDE && c.matrix_source == VIDEO_SOURCE_VUI);
  cfg.matrix = VIDEO_MATRIX_601;
  c = video_color_resolve(&cfg, 1, 1);
  assert(c.levels == VIDEO_LEVELS_LIMITED && c.matrix == VIDEO_MATRIX_601);
  assert(c.matrix_source == VIDEO_SOURCE_OVERRIDE);
  cfg.levels = VIDEO_LEVELS_LEGACY;
  c = video_color_resolve(&cfg, 1, 1);
  assert(c.levels == VIDEO_LEVELS_LEGACY && c.matrix == VIDEO_MATRIX_AUTO);
  assert(cfg.requested_range == COLOR_RANGE_FULL && cfg.requested_space == COLORSPACE_REC_709);

  for(int id=0;id<=6;id++){
    cfg=(video_color_config_t){.steam=true,.steam_space=id};
    c=video_color_resolve(&cfg,-1,-1);
    if(id<1 || id>4) {assert(c.levels==VIDEO_LEVELS_LEGACY);continue;}
    assert(c.matrix==(id<=2?VIDEO_MATRIX_601:VIDEO_MATRIX_709));
    assert(c.levels==(id%2?VIDEO_LEVELS_LIMITED:VIDEO_LEVELS_FULL));
    assert(c.matrix_source==VIDEO_SOURCE_START && c.levels_source==VIDEO_SOURCE_START);
    c=video_color_resolve(&cfg,0,1);
    assert(c.levels==VIDEO_LEVELS_LIMITED && c.matrix==VIDEO_MATRIX_709);
    cfg.matrix=VIDEO_MATRIX_601;
    c=video_color_resolve(&cfg,-1,1);
    assert(c.matrix==VIDEO_MATRIX_601 && c.matrix_source==VIDEO_SOURCE_OVERRIDE);
  }
  cfg = (video_color_config_t){.steam = true};
  c = video_color_resolve(&cfg, -1, -1);
  assert(c.levels == VIDEO_LEVELS_LEGACY && c.levels_source == VIDEO_SOURCE_STEAM);
  c = video_color_resolve(&cfg, 0, -1);
  assert(c.levels == VIDEO_LEVELS_LIMITED && c.matrix == VIDEO_MATRIX_601);
  cfg.matrix = VIDEO_MATRIX_709;
  c = video_color_resolve(&cfg, -1, -1);
  assert(c.levels == VIDEO_LEVELS_FULL && c.matrix == VIDEO_MATRIX_709);
  assert(c.levels_source == VIDEO_SOURCE_STEAM && c.matrix_source == VIDEO_SOURCE_OVERRIDE);
}

int main(void)
{
  video_color_config_t cfg={0};
  video_color_t prev=video_color_resolve(&cfg,1,1);
  video_color_t held=video_color_follow(&cfg,-1,-1,prev);
  assert(held.matrix==VIDEO_MATRIX_709 && held.levels==VIDEO_LEVELS_FULL);
  assert(held.matrix_source==VIDEO_SOURCE_HELD && held.levels_source==VIDEO_SOURCE_HELD);
  held=video_color_follow(&cfg,0,-1,held);
  assert(held.matrix==VIDEO_MATRIX_709 && held.levels==VIDEO_LEVELS_LIMITED);
  assert(video_color_follow(&cfg,0,6,held).matrix==VIDEO_MATRIX_601);
  assert(video_color_follow(&cfg,0,9,held).matrix_source==VIDEO_SOURCE_REQUEST);
  cfg.matrix=VIDEO_MATRIX_601;
  assert(video_color_follow(&cfg,-1,-1,prev).matrix_source==VIDEO_SOURCE_OVERRIDE);
  test_selection();
  test_pixels();
  puts("PASS NV12 shader arithmetic, neutral ramps, saturated vectors, VUI, overrides and legacy.");
  return 0;
}
