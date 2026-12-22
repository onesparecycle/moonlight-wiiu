// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <xml.h>
#define ARTWORK_SIZE 84
void artwork_load_page(PAPP_LIST apps, int first);
const uint8_t *artwork_get(int slot);
void artwork_clear(void);
