// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dsu_wire.h"

// One session. Open on the main thread immediately before the input worker
// starts. Only that worker ticks. Join it before closing on the main thread.
// The peer must be the configured Sunshine host as a numeric private IPv4.
// DSU itself provides neither encryption nor authentication.
bool dsu_open(const char *ipv4);
void dsu_tick(const DsuSample *sample, uint64_t us);
void dsu_close(uint64_t us);
