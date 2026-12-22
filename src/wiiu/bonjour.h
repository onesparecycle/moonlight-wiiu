// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ip_hints.h"
#include "mdns.h"

// Keep this session static or heap-allocated and zero it before first use.
// Single owner on the menu thread. Do not copy while a socket is active.
typedef struct {
    bool active, failed;
    int count;
    MdnsHost hosts[MDNS_MAX_HOSTS];

    // Private state for one bounded search, including work buffers.
    int fd;
    IpNetwork net;
    uint32_t started_ms;
    unsigned round;
    Mdns model;
    uint8_t packet[9001];
    MdnsHost candidates[MDNS_MAX_HOSTS * 4];
    uint8_t peers[MDNS_MAX_HOSTS * 2][4];
    unsigned peer_count;
} Bonjour;

// Pass NULL target to browse Sunshine or a .local name for IPv4 resolution.
// Open clears previous results and sends the first query. Poll once per UI
// frame and repaint on true. Wrap-safe monotonic time, in milliseconds.
bool bonjour_open(Bonjour *b, const IpNetwork *net, const char *target, uint32_t now_ms);
bool bonjour_poll(Bonjour *b, uint32_t now_ms);
// Synchronous, idempotent and safe on zero state. Keeps the latest results.
void bonjour_close(Bonjour *b);
