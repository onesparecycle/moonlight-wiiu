// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>

// UI thread only. Historical hints never authorize pairing or connections.
// Record only confirmed paired/unpaired results. Ignore failed status checks.
void pair_history_record(const char *address, bool paired);
bool pair_history_seen(const char *address);
