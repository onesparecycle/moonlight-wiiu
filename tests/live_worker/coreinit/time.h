// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <time.h>
#include <stdatomic.h>

typedef int64_t OSTime;
#define OSTicksToMilliseconds(t) ((uint64_t)(t))
#define OSMillisecondsToTicks(t) ((OSTime)(t))
static atomic_uint offset_ms;
static OSTime OSGetSystemTime(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000+t.tv_nsec/1000000+atomic_load(&offset_ms);
}
