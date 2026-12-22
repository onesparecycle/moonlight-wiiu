// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>

// An isolated build or test may override either path. Never inspect the real
// legacy installation from a build with a custom data directory.
#ifndef WARPU_PATH
#ifdef MOONLIGHT_WIIU_PATH
#define WARPU_PATH MOONLIGHT_WIIU_PATH
#else
#define WARPU_PATH "/vol/external01/wiiu/apps/warpu"
#ifndef WARPU_LEGACY_PATH
#define WARPU_LEGACY_PATH "/vol/external01/wiiu/apps/moonlight"
#endif
#endif
#endif

#define WARPU_KEYS WARPU_PATH "/keys"
#define WARPU_CONFIG WARPU_PATH "/warpu.conf"

// Run before loading configuration or opening credentials. On failure the
// caller must not let the pairing library create a replacement identity.
bool storage_prepare(void);
