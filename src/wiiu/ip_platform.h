// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ip_hints.h"

typedef struct {
    uint32_t ms, hold;          // Wrapping monotonic milliseconds and VPAD button masks
    float stick_x, stick_y;     // Left stick, positive right/up
    bool fresh;                 // A fresh wheel sample, including return to center
    bool touch_fresh;           // Only a new GamePad packet can report a release
    bool touched, valid;        // A held contact may temporarily lack a valid point
    int x, y;                   // 1280x720, meaningful only when valid
} IpPlatformInput;

// Menu thread only. Read the current poll without touching the controller queues.
IpPlatformInput ip_platform_input(void);

// Read the active address in display order. An unavailable mask stays zero.
bool ip_platform_local(IpNetwork *network);

// The existing menu poll supplies its reports once, before dispatching buttons.
struct VPADStatus;
struct KPADStatus;
void ip_platform_begin(uint32_t ms, const struct VPADStatus *gamepad);
uint32_t ip_platform_extension(int channel, const struct KPADStatus *pad);
