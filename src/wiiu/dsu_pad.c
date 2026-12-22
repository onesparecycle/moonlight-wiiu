// SPDX-License-Identifier: GPL-3.0-or-later
#include "dsu_pad.h"
#include <math.h>

typedef struct {
  bool active;
  uint8_t id;
  uint16_t x, y;
} Contact;

static Contact pen;

void dsu_pad_reset(void) {
  pen = (Contact){0};
}

static uint16_t digital(uint32_t held) {
  // DSU bytes 16 and 17, least significant bit first. Nintendo button
  // positions stay native even when Moonlight's Xbox layout is swapped.
  static const uint32_t keys[16] = {
    VPAD_BUTTON_MINUS, VPAD_BUTTON_STICK_L, VPAD_BUTTON_STICK_R, VPAD_BUTTON_PLUS,
    VPAD_BUTTON_UP, VPAD_BUTTON_RIGHT, VPAD_BUTTON_DOWN, VPAD_BUTTON_LEFT,
    VPAD_BUTTON_ZL, VPAD_BUTTON_ZR, VPAD_BUTTON_L, VPAD_BUTTON_R,
    VPAD_BUTTON_X, VPAD_BUTTON_A, VPAD_BUTTON_B, VPAD_BUTTON_Y
  };
  uint16_t bits = 0;
  for (unsigned i = 0; i < 16; ++i)
    if (held & keys[i]) bits |= 1u << i;
  return bits;
}

static uint8_t axis(float v) {
  // VPAD and DSU both use positive Y for up. Do not stack another deadzone
  // on top of console calibration and the emulator's stick profile.
  if (!isfinite(v)) return 128;
  if (v <= -1.0f) return 0;
  if (v >= 1.0f) return 255;
  return (uint8_t)(128.5f + v * (v < 0.0f ? 128.0f : 127.0f));
}

static void touch(DsuSample *out, const VPADTouchData *raw) {
  if (!raw->touched) {
    pen.active = false;
  } else {
    VPADTouchData point = {0};
    VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_854X480, &point, raw);
    // New contacts require a good pair. Keep the last complete coordinates
    // through isolated invalid samples and on release, avoiding a jump to 0,0.
    if (point.touched && raw->validity == VPAD_VALID && point.validity == VPAD_VALID) {
      if (!pen.active) ++pen.id;
      pen.active = true;
      pen.x = point.x > 853 ? 853 : point.x;
      pen.y = point.y > 479 ? 479 : point.y;
    }
  }
  out->touching = pen.active;
  out->touch_id = pen.id;
  out->x = pen.x;
  out->y = pen.y;
}

static float finite_or_zero(float v) {
  return isfinite(v) ? v : 0.0f;
}

void dsu_pad_sample(DsuSample *out, const VPADStatus *vpad, bool motion) {
  *out = (DsuSample){
    .buttons = digital(vpad->hold),
    .home = (vpad->hold & VPAD_BUTTON_HOME) != 0,
    .lx = axis(vpad->leftStick.x),
    .ly = axis(vpad->leftStick.y),
    .rx = axis(vpad->rightStick.x),
    .ry = axis(vpad->rightStick.y),
  };
  touch(out, &vpad->tpNormal);
  if (!motion) return;

  // Experimental inverse of Cemu's DSU -> VPAD convention. The WUT struct
  // uses g and (assumed) turns/s. DSU takes g and pitch/yaw/roll in deg/s.
  // Validate signs and scale on hardware as described in tests/dsu_pad.
  const VPADVec3D *a = &vpad->accelorometer.acc; // WUT's field spelling
  out->accel[0] = finite_or_zero(-a->x);
  out->accel[1] = finite_or_zero( a->y);
  out->accel[2] = finite_or_zero(-a->z);
  out->gyro[0] = finite_or_zero(-360.0f * vpad->gyro.x);
  out->gyro[1] = finite_or_zero(-360.0f * vpad->gyro.y);
  out->gyro[2] = finite_or_zero( 360.0f * vpad->gyro.z);
}
