// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mdns.h"

#define PC_SLOTS 8

typedef struct {
    const char *address, *name;
    bool steam, paired;
} PcSaved;

typedef struct {
    char host[256], name[64], ip[16];
    int slot;       // Configured index, or -1 for a new Sunshine computer.
    uint16_t port;  // Port in host order. ip[0] marks a live advertisement.
    bool steam, paired;
} PcRow;

typedef struct {
    PcRow rows[PC_SLOTS + MDNS_MAX_HOSTS];
    int count, selected;
} PcList;

// Initialize to zero. Refresh in place. Saved profiles keep their original
// addresses. All returned strings are owned by the list.
void pc_list_update(PcList *list, const PcSaved *saved, int saved_count,
                    const MdnsHost *found, int found_count);
