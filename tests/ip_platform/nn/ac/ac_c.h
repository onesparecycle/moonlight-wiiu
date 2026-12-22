// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
typedef struct { int32_t value; } NNResult;
static inline int NNResult_IsFailure(NNResult result) { return result.value < 0; }
NNResult ACGetAssignedAddress(uint32_t *address);
