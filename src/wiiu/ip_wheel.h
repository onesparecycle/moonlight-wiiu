// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Shared limits for input adapters. Both axes must return to the center.
enum { IP_WHEEL_MAX_GAP_MS = 150 };
#define IP_WHEEL_NEUTRAL 0.20f

enum {
    IP_WHEEL_UP    = 1u << 0, IP_WHEEL_DOWN  = 1u << 1,
    IP_WHEEL_LEFT  = 1u << 2, IP_WHEEL_RIGHT = 1u << 3,
    IP_WHEEL_L     = 1u << 4, IP_WHEEL_R     = 1u << 5,
    IP_WHEEL_ZL    = 1u << 6, IP_WHEEL_ZR    = 1u << 7
};

typedef struct {
    uint32_t now_ms;           // Monotonic milliseconds, may wrap.
    unsigned pressed, held;    // Edge and level masks from this sample.
    float stick_x, stick_y;    // -1..1, positive right/up.
} IpWheelInput;

typedef struct {
    uint8_t octet[4];          // Read-only view for drawing and applying.
    int cursor;
    float offset;              // Fraction of a row toward the next higher value.

    // Internal motion state. Each dialog owns its own instance.
    uint32_t last_ms, age_ms;
    int motion, remainder, drag_y;
    bool wait_neutral;
} IpWheel;

void ip_wheel_reset(IpWheel *wheel, const uint8_t octet[4], int cursor);

// All bool results mean the view changed. Poll only on fresh samples.
// Cancel on leaving the dialog, changing modes, or lifting the pen.
bool ip_wheel_poll(IpWheel *wheel, const IpWheelInput *input);
bool ip_wheel_cancel(IpWheel *wheel);

// For a tap, pass zero to select or a signed delta for an arrow.
// Capture once and skip pad polling until release. Pull down to bring the
// higher value above the selection into the center of the wheel.
bool ip_wheel_step(IpWheel *wheel, int cursor, int delta);
bool ip_wheel_drag_begin(IpWheel *wheel, int cursor, int y);
bool ip_wheel_drag(IpWheel *wheel, int y, int pixels_per_step);
