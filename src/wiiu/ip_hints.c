// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_hints.h"

#include <stdio.h>
#include <string.h>

bool ip_parse(const char *text, uint8_t out[4])
{
    if (!text || !out) return false;
    uint8_t parsed[4];
    for (int i = 0; i < 4; ++i) {
        const char *start = text;
        unsigned n = 0;
        while (*text >= '0' && *text <= '9') {
            n = n * 10 + (unsigned)(*text++ - '0');
            if (n > 255 || (text - start > 1 && *start == '0')) return false;
        }
        if (text == start || *text != (i == 3 ? '\0' : '.')) return false;
        parsed[i] = (uint8_t)n;
        if (i < 3) ++text;
    }
    memcpy(out, parsed, 4);
    return true;
}

void ip_format(const uint8_t ip[4], char out[16])
{
    snprintf(out, 16, "%u.%u.%u.%u", (unsigned)ip[0], (unsigned)ip[1],
             (unsigned)ip[2], (unsigned)ip[3]);
}

void ip_hint_format(const IpHint *hint, char out[16])
{
    const uint8_t *ip = hint->ip;
    if (hint->octets == 2)
        snprintf(out, 16, "%u.%u.*.*", (unsigned)ip[0], (unsigned)ip[1]);
    else if (hint->octets == 3)
        snprintf(out, 16, "%u.%u.%u.*", (unsigned)ip[0], (unsigned)ip[1], (unsigned)ip[2]);
    else
        ip_format(ip, out);
}

static uint32_t number(const uint8_t ip[4])
{
    return (uint32_t)ip[0] << 24 | (uint32_t)ip[1] << 16 | (uint32_t)ip[2] << 8 | ip[3];
}

int ip_prefix_bits(const IpNetwork *net)
{
    if (!net) return -1;
    uint32_t mask = number(net->mask);
    if (!mask) return -1;
    int bits = 0;
    while (mask & UINT32_C(0x80000000)) {
        ++bits;
        mask <<= 1;
    }
    return mask ? -1 : bits;
}

static IpKind address_kind(const uint8_t ip[4])
{
    if (ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) ||
        (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31)) return IP_PRIVATE;
    if (ip[0] == 100 && ip[1] >= 64 && ip[1] <= 127) return IP_CGNAT;
    if (ip[0] == 169 && ip[1] == 254) return IP_LINK_LOCAL;
    if (ip[0] == 127) return IP_LOOPBACK;
    if (ip[0] >= 224 && ip[0] <= 239) return IP_MULTICAST;
    if (number(ip) == UINT32_MAX) return IP_BROADCAST;
    if (!ip[0] || ip[0] >= 240) return IP_RESERVED;
    // Documentation and benchmark networks are not WAN destinations.
    if ((ip[0] == 192 && ip[1] == 0 && ip[2] == 2) ||
        (ip[0] == 198 && ip[1] == 51 && ip[2] == 100) ||
        (ip[0] == 203 && ip[1] == 0 && ip[2] == 113) ||
        (ip[0] == 198 && (ip[1] == 18 || ip[1] == 19))) return IP_RESERVED;
    return IP_PUBLIC;
}

static bool unicast(IpKind kind)
{
    return kind == IP_PRIVATE || kind == IP_PUBLIC || kind == IP_CGNAT || kind == IP_LINK_LOCAL;
}

bool ip_same_subnet(const IpNetwork *net, const uint8_t ip[4])
{
    return ip_prefix_bits(net) > 0 && unicast(address_kind(net->local)) &&
           ((number(net->local) ^ number(ip)) & number(net->mask)) == 0;
}

IpKind ip_classify(const IpNetwork *net, const uint8_t ip[4])
{
    IpKind kind = address_kind(ip);
    if (!net || !unicast(kind)) return kind;
    if (!memcmp(net->local, ip, 4)) return IP_SELF;
    // A final 0 or 255 alone says nothing about a host on another subnet.
    // On /31 point-to-point links both addresses can be endpoints.
    if (ip_same_subnet(net, ip) && ip_prefix_bits(net) <= 30) {
        uint32_t hosts = ~number(net->mask);
        if ((number(ip) & hosts) == 0) return IP_NETWORK;
        if ((number(ip) & hosts) == hosts) return IP_BROADCAST;
    }
    return kind;
}

const char *ip_label(IpKind kind)
{
    switch (kind) {
        case IP_PRIVATE:    return "Private";
        case IP_PUBLIC:     return "Public / WAN";
        case IP_CGNAT:      return "Shared / CGNAT";
        case IP_LINK_LOCAL: return "Link-local";
        case IP_SELF:       return "This Wii U";
        case IP_NETWORK:    return "Network address";
        case IP_BROADCAST:  return "Broadcast";
        case IP_MULTICAST:  return "Multicast";
        case IP_LOOPBACK:   return "Loopback";
        case IP_RESERVED:   return "Reserved";
    }
    return "Unknown";
}

int ip_prefill(const IpNetwork *net, uint8_t ip[4])
{
    if (!net || !ip || address_kind(net->local) != IP_PRIVATE) return 0;
    int bits = ip_prefix_bits(net);
    if (bits == 32) return 0;

    // Keep the editable last number on the console's side of any subnet
    // boundary. A missing mask permits a shortcut, never a subnet claim.
    unsigned self = net->local[3], lo = 1, hi = 254;
    if (bits >= 25) {
        unsigned base = self & net->mask[3];
        unsigned end = base | (255u - net->mask[3]);
        lo = base + (bits != 31);
        hi = end - (bits != 31);
    }
    unsigned draft = lo <= 100 && 100 <= hi ? 100 : (lo + hi) / 2;
    if (draft == self) draft = draft == hi ? draft - 1 : draft + 1;
    memcpy(ip, net->local, 3);
    ip[3] = (uint8_t)draft;
    return 3;
}

struct choices {
    const IpNetwork *net;
    const uint8_t *typed;
    unsigned locked;
    IpHint *out;
    size_t size, capacity;
};

static void offer(struct choices *list, IpHint hint)
{
    if (list->typed) {
        const uint8_t *typed = list->typed;
        // A prefix keeps the remaining numbers where possible. If the
        // previous suffix would address the Wii U, use the draft instead.
        if (hint.octets < 4) {
            uint8_t last = hint.ip[3];
            memcpy(hint.ip + hint.octets, typed + hint.octets, 4 - hint.octets);
            if (ip_classify(list->net, hint.ip) != IP_PRIVATE ||
                (hint.source == IP_LOCAL && ip_prefix_bits(list->net) > 0 &&
                 !ip_same_subnet(list->net, hint.ip))) hint.ip[3] = last;
        }
        for (int i = 0; i < 4; ++i)
            if ((list->locked & (1u << i)) && typed[i] != hint.ip[i]) return;
        if (!memcmp(hint.ip, typed, 4)) return;
    }
    if (!unicast(ip_classify(list->net, hint.ip))) return;
    for (size_t i = 0; i < list->size; ++i) {
        IpHint *prev = &list->out[i];
        if (!memcmp(prev->ip, hint.ip, 4)) {
            // A saved host can coincide with a prefix's editable default.
            if (hint.source == IP_SAVED) *prev = hint;
            return;
        }
        if (prev->octets == hint.octets && !memcmp(prev->ip, hint.ip, hint.octets)) return;
    }
    if (list->size < list->capacity) list->out[list->size++] = hint;
}

size_t ip_hints(const IpNetwork *net, const char *const *saved, size_t count,
                const uint8_t typed[4], unsigned typed_mask,
                IpHint *out, size_t capacity)
{
    if (!out || !capacity || (!typed && typed_mask) || (typed_mask & ~15u)) return 0;
    struct choices list = {net, typed, typed_mask, out, 0, capacity};

    IpHint local = {.octets = 3, .source = IP_LOCAL, .label = "Wii U prefix"};
    if (ip_prefill(net, local.ip)) offer(&list, local);

    // Within each group, preserve the caller's order. No DNS or probing.
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t i = 0; saved && i < count; ++i) {
            IpHint host = {.octets = 4, .source = IP_SAVED};
            if (!ip_parse(saved[i], host.ip)) continue;
            bool nearby = ip_same_subnet(net, host.ip);
            if (nearby != (pass == 0)) continue;
            host.label = nearby ? "Saved LAN" :
                         address_kind(host.ip) == IP_PUBLIC ? "Saved WAN" : "Saved";
            offer(&list, host);
        }
    }

    // Complete even an unusual private prefix, e.g. 172.29 or 10.47.
    if ((typed_mask & 3u) == 3u && address_kind(typed) == IP_PRIVATE) {
        static const uint8_t third[] = {1, 0, 2, 10, 100};
        for (size_t i = 0; i < sizeof third && list.size < capacity; ++i)
            offer(&list, (IpHint){{typed[0], typed[1], third[i], 100}, 3, IP_COMMON, "Common"});
    }
    static const IpHint common[] = {
        {{192, 168, 1, 100},  3, IP_COMMON, "Common"},
        {{192, 168, 0, 100},  3, IP_COMMON, "Common"},
        {{10, 0, 0, 100},     2, IP_COMMON, "Common"},
        {{172, 16, 0, 100},   2, IP_COMMON, "Common"},
        {{10, 1, 0, 100},     2, IP_COMMON, "Common"},
        {{172, 20, 10, 100},  3, IP_COMMON, "Common"},
        {{192, 168, 2, 100},  3, IP_COMMON, "Common"},
        {{192, 168, 50, 100}, 3, IP_COMMON, "Common"},
        {{10, 10, 0, 100},    2, IP_COMMON, "Common"},
        {{172, 31, 0, 100},   2, IP_COMMON, "Common"},
    };
    for (size_t i = 0; i < sizeof common / sizeof *common && list.size < capacity; ++i)
        offer(&list, common[i]);
    return list.size;
}
