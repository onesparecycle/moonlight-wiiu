// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../config.h"
#include <client.h>

// UI thread only. All strings belong to this value, never to the server list.
typedef struct {
    int id;
    char name[256], host[256], profile[PROFILE_ID_LENGTH], uuid[96];
    bool is_switch, motion, pinned, played;
} ShelfGame;

// Feed the result of an explicit host check (including mDNS lookup failure).
// A selection becomes launchable only on fresh paired status and app identity.
void shelf_connect_result(PCONFIGURATION c, PSERVER_DATA server, bool cancelled);
bool shelf_take(ShelfGame *out);
bool shelf_verify(GS_CLIENT client, PSERVER_DATA server, PCONFIGURATION c, const ShelfGame *game);
void shelf_note_stream(const CONFIGURATION *c, const SERVER_DATA *server, int id,
                       const char *name, bool is_switch, bool motion);
void shelf_flush(void);
