// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// All addresses are four octets in display order. A zero mask is unknown.
typedef struct {
    uint8_t local[4], mask[4];
} IpNetwork;

typedef enum {
    IP_PRIVATE, IP_PUBLIC, IP_CGNAT, IP_LINK_LOCAL, IP_SELF, IP_NETWORK,
    IP_BROADCAST, IP_MULTICAST, IP_LOOPBACK, IP_RESERVED
} IpKind;

typedef enum { IP_LOCAL, IP_SAVED, IP_COMMON } IpSource;
typedef struct {
    uint8_t ip[4];      // Ready to copy into the editor as a draft
    uint8_t octets;    // 2 or 3 for a prefix, 4 for a saved host
    IpSource source;
    const char *label; // Static storage
} IpHint;

bool ip_parse(const char *text, uint8_t out[4]);
void ip_format(const uint8_t ip[4], char out[16]);
void ip_hint_format(const IpHint *hint, char out[16]);

// net may be NULL. Unknown or invalid masks return -1 and never match.
int ip_prefix_bits(const IpNetwork *net);
bool ip_same_subnet(const IpNetwork *net, const uint8_t ip[4]);
IpKind ip_classify(const IpNetwork *net, const uint8_t ip[4]);
const char *ip_label(IpKind kind);

// For an empty editor. Returns 3 and sets a draft with an editable final
// octet, or returns 0 and leaves ip unchanged if no local shortcut applies.
int ip_prefill(const IpNetwork *net, uint8_t ip[4]);

// Bit i preserves typed[i] in every draft. typed may be NULL if typed_mask
// is zero. Saved entries are dotted-decimal strings in preference order.
size_t ip_hints(const IpNetwork *net, const char *const *saved, size_t count,
                const uint8_t typed[4], unsigned typed_mask,
                IpHint *out, size_t capacity);
