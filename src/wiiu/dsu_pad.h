// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vpad/input.h>
#include "dsu_wire.h"

// Single input-thread owner. Reset before the first sample of each session
// and on a pad disconnect. Pass only fresh VPADRead samples.
void dsu_pad_reset(void);
void dsu_pad_sample(DsuSample *out, const VPADStatus *vpad, bool motion);
