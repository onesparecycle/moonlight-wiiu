// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vpad/input.h>
#include "session.h"
#include <math.h>

static inline int16_t steam_axis(float f) {
    if (!isfinite(f)) return 0;
    if (f >= 1.0f) return 32767;
    if (f <= -1.0f) return -32767;
    return (int16_t)(f * 32767.0f);
}

// SDL controller order. Positive Y points down, opposite to VPAD.
static inline sl_gamepad steam_map(const VPADStatus *v, bool swap) {
    const uint32_t buttons[] = {
        swap ? VPAD_BUTTON_B : VPAD_BUTTON_A, swap ? VPAD_BUTTON_A : VPAD_BUTTON_B,
        swap ? VPAD_BUTTON_Y : VPAD_BUTTON_X, swap ? VPAD_BUTTON_X : VPAD_BUTTON_Y,
        VPAD_BUTTON_MINUS, VPAD_BUTTON_HOME, VPAD_BUTTON_PLUS,
        VPAD_BUTTON_STICK_L, VPAD_BUTTON_STICK_R, VPAD_BUTTON_L, VPAD_BUTTON_R,
        VPAD_BUTTON_UP, VPAD_BUTTON_DOWN, VPAD_BUTTON_LEFT, VPAD_BUTTON_RIGHT
    };
    sl_gamepad pad = {.axes = {
        steam_axis(v->leftStick.x), steam_axis(-v->leftStick.y),
        steam_axis(v->rightStick.x), steam_axis(-v->rightStick.y),
        (v->hold & VPAD_BUTTON_ZL) ? 32767 : 0, (v->hold & VPAD_BUTTON_ZR) ? 32767 : 0
    }};
    for (unsigned i = 0; i < sizeof buttons / sizeof *buttons; ++i)
        if (v->hold & buttons[i]) pad.buttons |= 1u << i;
    return pad;
}

// Set before starting the input worker. Clear only after joining it.
void wiiu_steam_input(sl_session *owner);
