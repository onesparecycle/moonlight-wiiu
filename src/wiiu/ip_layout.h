// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui_geometry.h"

// Shared hit regions. Keep hit testing independent of the drawing backend.
enum { IP_BACK, IP_NAME, IP_PAD, IP_HINT, IP_APPLY };
static inline UiRect ip_action_rect(int i)
{
    static const int x[] = {62,262,492,702,912,1232};
    return ui_rect(x[i],633,x[i+1]-x[i]-14,65);
}

static inline UiRect ip_column(int i) { return ui_rect(64+296*i,163,264,257); }
static inline UiRect ip_choice(int i) { return ui_rect(64+292*i,442,277,88); }
static inline UiRect ip_part_rect(int i) { return ui_rect(73+i*130,379,117,65); }
static inline UiRect ip_digit_rect(int k) { return ui_rect(639+(k%3)*196,141+(k/3)*112,183,98); }
