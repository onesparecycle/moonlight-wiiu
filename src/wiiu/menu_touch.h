// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <vpad/input.h>
void menu_touch_begin_poll(void);
void menu_touch_sample(const VPADTouchData *raw);
bool menu_touch_take(int *x, int *y);
