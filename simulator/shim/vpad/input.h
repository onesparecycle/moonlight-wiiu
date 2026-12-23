// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Simulated button bits. These match the web adapter and the menu test fixture.
enum {
    VPAD_BUTTON_A=1, VPAD_BUTTON_B=2, VPAD_BUTTON_X=4, VPAD_BUTTON_Y=8,
    VPAD_BUTTON_UP=16, VPAD_BUTTON_DOWN=32, VPAD_BUTTON_LEFT=64, VPAD_BUTTON_RIGHT=128,
    VPAD_BUTTON_L=256, VPAD_BUTTON_R=512, VPAD_BUTTON_MINUS=1024, VPAD_BUTTON_PLUS=2048,
    VPAD_BUTTON_ZR=4096, VPAD_BUTTON_ZL=8192, VPAD_BUTTON_STICK_R=16384, VPAD_BUTTON_STICK_L=32768
};
typedef struct { unsigned short x,y; int touched, validity; } VPADTouchData;
#define VPAD_VALID 0
#define VPAD_CHAN_0 0
#define VPAD_TP_1280X720 0
static inline void VPADGetTPCalibratedPointEx(int chan, int scale, VPADTouchData *point, const VPADTouchData *raw)
{
    (void)chan; (void)scale; *point=*raw;
}
