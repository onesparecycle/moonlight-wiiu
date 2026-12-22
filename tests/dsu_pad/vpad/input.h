// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Host-only model of the VPAD fields consumed by the mapper, not an ABI.
typedef int VPADChan;
enum {
  VPAD_TP_854X480 = 2, VPAD_CHAN_0 = 0, VPAD_VALID = 0, VPAD_INVALID_X = 1, VPAD_INVALID_Y = 2,
  VPAD_BUTTON_A=0x8000, VPAD_BUTTON_B=0x4000, VPAD_BUTTON_X=0x2000, VPAD_BUTTON_Y=0x1000,
  VPAD_BUTTON_LEFT=0x800, VPAD_BUTTON_RIGHT=0x400, VPAD_BUTTON_UP=0x200, VPAD_BUTTON_DOWN=0x100,
  VPAD_BUTTON_ZL=0x80, VPAD_BUTTON_ZR=0x40, VPAD_BUTTON_L=0x20, VPAD_BUTTON_R=0x10,
  VPAD_BUTTON_PLUS=8, VPAD_BUTTON_MINUS=4, VPAD_BUTTON_HOME=2, VPAD_BUTTON_SYNC=1,
  VPAD_BUTTON_TV=0x10000, VPAD_BUTTON_STICK_R=0x20000, VPAD_BUTTON_STICK_L=0x40000
};
typedef struct { float x,y,z; } VPADVec3D;
typedef struct { uint16_t x,y,touched,validity; } VPADTouchData;
typedef struct {
  uint32_t hold;
  struct { float x,y; } leftStick, rightStick;
  struct { VPADVec3D acc; } accelorometer;
  VPADVec3D gyro;
  VPADTouchData tpNormal;
} VPADStatus;
void VPADGetTPCalibratedPointEx(VPADChan chan, int resolution, VPADTouchData *point, const VPADTouchData *raw);
