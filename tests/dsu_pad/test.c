// SPDX-License-Identifier: GPL-3.0-or-later
#include "dsu_pad.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static VPADTouchData calibrated;

void VPADGetTPCalibratedPointEx(VPADChan chan, int resolution, VPADTouchData *point, const VPADTouchData *raw) {
  assert(chan == VPAD_CHAN_0 && resolution == VPAD_TP_854X480 && raw->touched);
  *point = calibrated;
}

static void buttons(void) {
  static const struct { uint32_t held; uint16_t expected; } cases[] = {
    {VPAD_BUTTON_A,0x2000}, {VPAD_BUTTON_B,0x4000}, {VPAD_BUTTON_X,0x1000}, {VPAD_BUTTON_Y,0x8000},
    {VPAD_BUTTON_L,0x400}, {VPAD_BUTTON_R,0x800}, {VPAD_BUTTON_ZL,0x100}, {VPAD_BUTTON_ZR,0x200},
    {VPAD_BUTTON_LEFT,128}, {VPAD_BUTTON_UP,16}, {VPAD_BUTTON_RIGHT,32}, {VPAD_BUTTON_DOWN,64},
    {VPAD_BUTTON_STICK_L,2}, {VPAD_BUTTON_STICK_R,4}, {VPAD_BUTTON_MINUS,1}, {VPAD_BUTTON_PLUS,8},
    {VPAD_BUTTON_TV|VPAD_BUTTON_SYNC,0}, {VPAD_BUTTON_ZL|VPAD_BUTTON_A|VPAD_BUTTON_UP,0x2110},
  };
  DsuSample sample;
  VPADStatus vpad = {0};
  for (size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
    vpad.hold = cases[i].held;
    dsu_pad_sample(&sample, &vpad, false);
    assert(sample.buttons == cases[i].expected && !sample.home);
  }
  vpad.hold = VPAD_BUTTON_HOME;
  dsu_pad_sample(&sample, &vpad, false);
  assert(!sample.buttons && sample.home);
  vpad.hold = UINT32_MAX;
  dsu_pad_sample(&sample, &vpad, false);
  assert(sample.buttons == 0xffff && sample.home);
}

static void sticks(void) {
  DsuSample sample;
  VPADStatus v = {.leftStick = {-1,1}, .rightStick = {1,-1}};
  dsu_pad_sample(&sample, &v, false);
  assert(!sample.lx && !sample.ry && sample.ly == 255 && sample.rx == 255);
  v.leftStick.x = 2; v.leftStick.y = -2; v.rightStick.x = NAN; v.rightStick.y = 0;
  dsu_pad_sample(&sample, &v, false);
  assert(sample.lx == 255 && sample.ly == 0 && sample.rx == 128 && sample.ry == 128);
  int previous = 0;
  for (int i = -256; i <= 256; ++i) {
    v.leftStick.x = i / 256.0f;
    dsu_pad_sample(&sample, &v, false);
    assert(sample.lx >= previous && sample.lx <= previous + 1);
    if (i == 0) assert(sample.lx == 128);
    previous = sample.lx;
  }
}

static void contact(void) {
  DsuSample s;
  VPADStatus v = {.tpNormal = {3400,3550,1,VPAD_INVALID_X}};
  dsu_pad_reset();
  calibrated = (VPADTouchData){0,0,1,VPAD_VALID};
  dsu_pad_sample(&s, &v, false);
  assert(!s.touching);
  v.tpNormal.validity = VPAD_VALID;
  dsu_pad_sample(&s, &v, false);
  assert(s.touching && !s.x && !s.y);
  uint8_t id = s.touch_id;
  calibrated.x = 427; calibrated.y = 240;
  dsu_pad_sample(&s, &v, false);
  assert(s.touching && s.x == 427 && s.y == 240 && s.touch_id == id);
  calibrated.x = 853; calibrated.y = 479; calibrated.validity = VPAD_INVALID_Y;
  dsu_pad_sample(&s, &v, false);
  assert(s.touching && s.x == 427 && s.y == 240 && s.touch_id == id);
  calibrated.validity = VPAD_VALID;
  dsu_pad_sample(&s, &v, false);
  assert(s.touching && s.x == 853 && s.y == 479 && s.touch_id == id);
  v.tpNormal.touched = 0;
  dsu_pad_sample(&s, &v, false);
  assert(!s.touching && s.x == 853 && s.y == 479 && s.touch_id == id);
  v.tpNormal.touched = 1;
  calibrated.x = UINT16_MAX; calibrated.y = UINT16_MAX;
  dsu_pad_sample(&s, &v, false);
  assert(s.touching && s.x == 853 && s.y == 479 && s.touch_id != id);
  dsu_pad_reset();
  v.tpNormal.touched = 0;
  dsu_pad_sample(&s, &v, false);
  assert(!s.touching && !s.x && !s.y && !s.touch_id);
}

static void sensors(void) {
  DsuSample s;
  VPADStatus v = {.accelorometer.acc = {0.5f,-1,0.25f}, .gyro = {0.5f,-1,0.25f}};
  dsu_pad_sample(&s, &v, true);
  assert(s.accel[0] == -0.5f && s.accel[1] == -1 && s.accel[2] == -0.25f);
  assert(s.gyro[0] == -180 && s.gyro[1] == 360 && s.gyro[2] == 90);
  v.accelorometer.acc.x = INFINITY; v.gyro.y = NAN;
  dsu_pad_sample(&s, &v, true);
  assert(s.accel[0] == 0 && s.gyro[1] == 0);
  dsu_pad_sample(&s, &v, false);
  for (int i = 0; i < 3; ++i) assert(!s.accel[i] && !s.gyro[i]);
}

static void wire(void) {
  VPADStatus v = {
    .hold = VPAD_BUTTON_HOME | VPAD_BUTTON_UP | VPAD_BUTTON_A | VPAD_BUTTON_ZL,
    .leftStick = {-1,1},
    .tpNormal = {3000,3500,1,VPAD_VALID},
  };
  calibrated = (VPADTouchData){853,479,1,VPAD_VALID};
  uint8_t bytes[100];
  DsuSample s;
  dsu_pad_reset();
  dsu_pad_sample(&s, &v, false);
  assert(dsu_reply(bytes, DSU_SUBSCRIBE, &s, 1, 1000) == 100);
  assert(bytes[36] == 0x10 && bytes[37] == 0x21 && bytes[38] == 1 && !bytes[39]);
  assert(!bytes[40] && bytes[41] == 255 && bytes[42] == 128 && bytes[43] == 128);
  for (int i = 44; i < 56; i++)
    assert(bytes[i] == ((i == 47 || i == 50 || i == 55) ? 255 : 0));
  assert(bytes[56] && bytes[57] == s.touch_id);
  assert(bytes[58] == 0x55 && bytes[59] == 3 && bytes[60] == 0xdf && bytes[61] == 1);
  v.tpNormal.touched = 0;
  dsu_pad_sample(&s, &v, false);
  assert(dsu_reply(bytes, DSU_SUBSCRIBE, &s, 2, 2000) == 100 && !bytes[56]);
}

int main(void) {
  buttons(); sticks(); contact(); sensors(); wire();
  puts("DSU pad mapping OK");
}
