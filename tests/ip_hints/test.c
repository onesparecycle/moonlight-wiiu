// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_hints.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void parsing(void)
{
    const char *invalid[] = {
        NULL, "", " ", " 1.2.3.4", "1.2.3.4 ", ".1.2.3.4", "1.2.3.4.",
        "1..2.3", "1.2.3", "1.2.3.", "1.2.3.4.5", "1.2.3.4:80", "1.2.3.4\n",
        "256.0.0.0", "0.0.0.256", "0.0.0.99999999999999999999999999",
        "01.2.3.4", "0.0.00.0", "192.168.1.010", "1.+2.3.4", "-1.0.0.0",
        "1.0x10.0.0", "sunshine.local", "127.1", "::ffff:1.2.3.4"
    };
    uint8_t ip[4] = {6, 8, 10, 12};
    for (size_t i = 0; i < COUNT(invalid); ++i) {
        assert(!ip_parse(invalid[i], ip));
        assert(!memcmp(ip, (uint8_t[]){6, 8, 10, 12}, 4));
    }
    assert(!ip_parse("1.2.3.4", NULL));
    for (int n = 0; n <= 255; ++n) {
        uint8_t value[4] = {n, n, n, n};
        char text[16];
        ip_format(value, text);
        assert(ip_parse(text, ip) && !memcmp(value, ip, 4));
        if (n == 255) assert(!strcmp(text, "255.255.255.255"));
    }
}

static void kinds(void)
{
    const struct { const char *ip; IpKind kind; } cases[] = {
        {"0.0.0.0", IP_RESERVED}, {"0.1.2.3", IP_RESERVED},
        {"10.0.0.0", IP_PRIVATE}, {"10.255.255.255", IP_PRIVATE},
        {"172.15.255.255", IP_PUBLIC}, {"172.16.0.0", IP_PRIVATE},
        {"172.31.255.255", IP_PRIVATE}, {"172.32.0.0", IP_PUBLIC},
        {"192.168.255.255", IP_PRIVATE}, {"192.169.0.1", IP_PUBLIC},
        {"100.63.255.255", IP_PUBLIC}, {"100.64.0.0", IP_CGNAT},
        {"100.127.255.255", IP_CGNAT}, {"100.128.0.0", IP_PUBLIC},
        {"127.1.2.3", IP_LOOPBACK}, {"169.254.1.22", IP_LINK_LOCAL},
        {"224.0.0.0", IP_MULTICAST}, {"239.255.255.255", IP_MULTICAST},
        {"240.0.0.0", IP_RESERVED}, {"255.255.255.255", IP_BROADCAST},
        {"8.8.8.8", IP_PUBLIC}, {"192.0.2.4", IP_RESERVED},
        {"198.51.100.1", IP_RESERVED}, {"203.0.113.11", IP_RESERVED},
        {"198.19.1.10", IP_RESERVED}
    };
    for (size_t i = 0; i < COUNT(cases); ++i) {
        IpNetwork net = {0};
        assert(ip_parse(cases[i].ip, net.local));
        assert(ip_classify(NULL, net.local) == cases[i].kind);
        assert(*ip_label(cases[i].kind));
        if (cases[i].kind != IP_PRIVATE) {
            uint8_t draft[4] = {1, 2, 3, 4};
            assert(!ip_prefill(&net, draft));
            assert(!memcmp(draft, (uint8_t[]){1, 2, 3, 4}, 4));
        }
    }
}

static void masks(void)
{
    IpNetwork net = {{192, 168, 5, 96}, {255, 255, 254, 0}};
    uint8_t ip[4] = {192, 168, 4, 0};
    assert(ip_prefix_bits(&net) == 23 && ip_same_subnet(&net, ip));
    assert(ip_classify(&net, net.local) == IP_SELF);
    assert(ip_classify(&net, ip) == IP_NETWORK);
    ip[3] = 255;
    assert(ip_classify(&net, ip) == IP_PRIVATE);
    ip[2] = 5;
    assert(ip_classify(&net, ip) == IP_BROADCAST);
    ip[2] = 6;
    assert(!ip_same_subnet(&net, ip) && ip_classify(&net, ip) == IP_PRIVATE);

    net.mask[3] = 128; // Non-contiguous
    ip[2] = 5;
    assert(ip_prefix_bits(&net) == -1 && !ip_same_subnet(&net, ip));
    assert(ip_classify(&net, ip) == IP_PRIVATE);
    memset(net.mask, 0, 4);
    assert(ip_prefix_bits(NULL) == -1 && ip_prefix_bits(&net) == -1);
    assert(!ip_same_subnet(NULL, ip) && !ip_same_subnet(&net, ip));
    assert(ip_classify(&net, net.local) == IP_SELF);
    assert(ip_prefill(&net, ip) == 3 && !memcmp(ip, net.local, 3));

    // Exercise every last-byte boundary, including /31 peers and /32.
    for (int bits = 1; bits <= 32; ++bits) {
        net.mask[(bits-1)/8] |= 128u >> ((bits-1)%8);
        assert(ip_prefix_bits(&net) == bits);
        for (int self = 0; self <= 255; ++self) {
            net.local[3] = (uint8_t)self;
            if (bits == 32) {
                assert(!ip_prefill(&net, ip));
                continue;
            }
            assert(ip_prefill(&net, ip) == 3);
            assert(!memcmp(ip, net.local, 3) && ip[3] != self);
            assert(ip_same_subnet(&net, ip));
            assert(ip_classify(&net, ip) == IP_PRIVATE);
            if (bits == 31) assert(ip[3] == (self ^ 1));
        }
    }
}

static void ranking(void)
{
    IpNetwork net = {{10, 20, 30, 100}, {255, 255, 255, 0}};
    const char *hosts[] = {
        "8.8.8.8", "pc.local", "10.20.30.0", "10.20.30.255", "10.20.30.100",
        "10.20.30.53", "8.8.8.8", "10.20.30.53", "10.20.30.9", "10.20.31.0",
        "127.0.0.1", "224.1.2.3", "100.72.6.1", NULL, "10.20.30.999"
    };
    const char *expected[] = {
        "10.20.30.*", "10.20.30.53", "10.20.30.9", "8.8.8.8", "10.20.31.0",
        "100.72.6.1", "192.168.1.*", "192.168.0.*", "10.0.*.*", "172.16.*.*"
    };
    IpHint hints[COUNT(expected)];
    assert(ip_hints(&net, hosts, COUNT(hosts), NULL, 0, hints, COUNT(hints)) == COUNT(hints));
    for (size_t i = 0; i < COUNT(expected); ++i) {
        char text[16];
        ip_hint_format(&hints[i], text);
        assert(!strcmp(expected[i], text));
        assert(hints[i].source == (i == 0 ? IP_LOCAL : i < 6 ? IP_SAVED : IP_COMMON));
    }
    assert(hints[0].ip[3] != net.local[3]);
    assert(!strcmp(hints[1].label, "Saved LAN"));
    assert(!strcmp(hints[3].label, "Saved WAN"));

    // A one-row menu should still expose a known host at the draft address.
    const char *exact[] = {"10.20.30.101"};
    assert(ip_hints(&net, exact, 1, NULL, 0, hints, 1) == 1);
    assert(hints[0].source == IP_SAVED && hints[0].octets == 4);

    // A matching third octet must not imply a verified subnet.
    memset(net.mask, 0, 4);
    IpHint small[3];
    assert(ip_hints(&net, hosts, COUNT(hosts), NULL, 0, small, 3) == 3);
    assert(!strcmp(small[1].label, "Saved WAN") && !strcmp(small[2].label, "Saved"));
    assert(!ip_hints(&net, hosts, COUNT(hosts), NULL, 1, hints, 1));
    assert(!ip_hints(&net, hosts, COUNT(hosts), NULL, 0, hints, 0));
    assert(!ip_hints(&net, hosts, COUNT(hosts), NULL, 0, NULL, 1));
}

static void editing(void)
{
    IpHint hints[24];
    IpNetwork net = {{192, 168, 1, 42}, {255, 255, 255, 0}};
    const char *hosts[] = {"1.2.3.4", "192.168.1.19", "10.20.30.40", "100.90.5.20"};
    const uint8_t drafts[][4] = {
        {10, 20, 30, 42}, {172, 28, 1, 44}, {192, 168, 1, 19}, {1, 9, 3, 4}, {8, 8, 8, 8}
    };
    size_t n = ip_hints(NULL, NULL, 0, NULL, 0, hints, COUNT(hints));
    assert(n >= 4 && hints[0].source == IP_COMMON);
    n = ip_hints(&net, NULL, 0, drafts[0], 0, hints, COUNT(hints));
    assert(n && hints[0].source == IP_LOCAL && hints[0].ip[3] != 42);
    n = ip_hints(&net, NULL, 0, drafts[0], 8, hints, COUNT(hints));
    assert(n && hints[0].source == IP_COMMON && hints[0].ip[3] == 42);
    for (unsigned second = 16; second <= 31; ++second) {
        uint8_t draft[] = {172, second, 18, 74};
        n = ip_hints(&net, NULL, 0, draft, 3, hints, COUNT(hints));
        assert(n && hints[0].ip[1] == second && hints[0].ip[3] == 74);
    }
    for (size_t d = 0; d < COUNT(drafts); ++d) {
        for (unsigned mask = 0; mask <= 15; ++mask) {
            const uint8_t *typed = drafts[d];
            n = ip_hints(&net, hosts, COUNT(hosts), typed, mask, hints, COUNT(hints));
            if (mask == 15 || (d == 4 && (mask & 1))) assert(!n);
            for (size_t i = 0; i < n; ++i) {
                const IpHint *h = &hints[i];
                assert(h->label && *h->label);
                assert(memcmp(typed, h->ip, 4));
                for (int k = 0; k < 4; ++k)
                    if (mask & (1u << k)) assert(typed[k] == h->ip[k]);
                if (h->source == IP_SAVED) {
                    char text[16];
                    ip_hint_format(h, text);
                    size_t j = 0;
                    while (j < COUNT(hosts) && strcmp(hosts[j], text)) ++j;
                    assert(j < COUNT(hosts));
                } else {
                    assert(ip_classify(&net, h->ip) == IP_PRIVATE);
                }
                for (size_t j = 0; j < i; ++j) assert(memcmp(h->ip, hints[j].ip, 4));
            }
        }
    }
}

int main(void)
{
    parsing();
    kinds();
    masks();
    ranking();
    editing();
    puts("IPv4 hints and classification passed");
    return 0;
}
