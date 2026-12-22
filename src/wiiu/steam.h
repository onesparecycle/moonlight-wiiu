// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../config.h"

bool steam_begin(const CONFIGURATION *config);
bool steam_tick(void);
void steam_end(void);
