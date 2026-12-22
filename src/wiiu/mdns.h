// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MDNS_MAX_HOSTS 8
#define MDNS_SERVICE "_nvstream._tcp.local"

typedef struct {
    char name[64], host[254]; // Display name, then DNS host without the final dot
    uint8_t ip[4];            // IPv4 bytes in display order
    uint16_t port;            // Host order, zero only for a direct address lookup
} MdnsHost;

// One bounded discovery window. Store on the heap or statically on Wii U.
// Fields below are implementation details. No allocation or socket ownership.
typedef struct {
    char target[254];
    uint16_t id;
    bool active;
    struct MdnsInstance {
        char name[64], host[254];
        uint16_t port;
        bool listed;
    } instances[MDNS_MAX_HOSTS * 2];
    struct MdnsAddress {
        char host[254];
        uint8_t ip[4];
    } addresses[MDNS_MAX_HOSTS * 4];
} Mdns;

// NULL target browses Sunshine. An explicit host uses only a local A query.
// The ID must be echoed by the response, including zero for regular mDNS.
bool mdns_local_name(const char *s);
bool mdns_start(Mdns *m, const char *target, uint16_t id);
// Round zero starts a query. Later rounds also request incomplete records.
// Provide 1200 bytes if possible. Zero return means no usable packet.
size_t mdns_query(const Mdns *m, unsigned round, uint8_t *out, size_t cap);
// True for a valid response matching this transaction, even if unrelated.
// Reject malformed packets without committing partial records.
bool mdns_feed(Mdns *m, const uint8_t *payload, size_t len);
// Results may have more than one IPv4 per host. Caller applies network policy.
size_t mdns_results(const Mdns *m, MdnsHost *out, size_t cap);
