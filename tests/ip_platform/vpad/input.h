// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

enum {
    VPAD_BUTTON_A=0x8000, VPAD_BUTTON_B=0x4000, VPAD_BUTTON_X=0x2000, VPAD_BUTTON_Y=0x1000,
    VPAD_BUTTON_LEFT=0x800, VPAD_BUTTON_RIGHT=0x400, VPAD_BUTTON_UP=0x200, VPAD_BUTTON_DOWN=0x100,
    VPAD_BUTTON_ZL=0x80, VPAD_BUTTON_ZR=0x40, VPAD_BUTTON_L=0x20, VPAD_BUTTON_R=0x10,
    VPAD_BUTTON_PLUS=8, VPAD_BUTTON_MINUS=4, VPAD_BUTTON_HOME=2,
    VPAD_BUTTON_STICK_R=0x20000, VPAD_BUTTON_STICK_L=0x40000,
    VPAD_STICK_L_EMULATION_UP=0x10000000,
    VPAD_CHAN_0=0, VPAD_VALID=0, VPAD_INVALID_X=1, VPAD_INVALID_Y=2, VPAD_TP_1280X720=1,
    VPAD_READ_SUCCESS=0, VPAD_READ_BUSY=-4
};
typedef int VPADReadError;
typedef struct { uint16_t x, y, touched, validity; } VPADTouchData;
typedef struct VPADStatus {
    uint32_t hold, trigger;
    struct { float x, y; } leftStick;
    VPADTouchData tpNormal;
} VPADStatus;

int VPADRead(int channel, VPADStatus *output, uint32_t count, VPADReadError *error);
void VPADGetTPCalibratedPointEx(int channel, int size, VPADTouchData *point, const VPADTouchData *raw);
