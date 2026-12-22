// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_touch.h"

// Called by the menu's VPAD polling path on the UI thread. A contact emits at
// most one event; invalid coordinates never turn a held pen into another tap.
static bool contact_emitted, pending;
static int tap_x, tap_y;

void menu_touch_begin_poll(void) { pending = false; }

void menu_touch_sample(const VPADTouchData *raw)
{
    if (!raw->touched) { contact_emitted = false; return; }
    if (contact_emitted || raw->validity != VPAD_VALID) return;
    VPADTouchData point = {0};
    VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720, &point, raw);
    if (!point.touched || point.validity != VPAD_VALID || point.x >= 1280 || point.y >= 720) return;
    contact_emitted = true;
    tap_x = point.x; tap_y = point.y; pending = true;
}

bool menu_touch_take(int *x, int *y)
{
    if (!pending) return false;
    pending = false;
    *x = tap_x; *y = tap_y;
    return true;
}
