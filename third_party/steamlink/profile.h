// MIT. Pairing profiles belong on the SD card, never in the application or its logs.
#pragma once
#include "util.h"
#include <stdio.h>
#include <string.h>

static inline bool sl_lan_address(const char *s) {
    if (!s) return false;
    uint32_t ip = 0;
    for (int i = 0; i < 4; ++i) {
        const char *start = s;
        unsigned n = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + (*s++ - '0');
            if (n > 255 || (s - start > 1 && *start == '0')) return false;
        }
        if (start == s || *s != (i == 3 ? 0 : '.')) return false;
        ip = (ip << 8) | n;
        if (i != 3) ++s;
    }
    return (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
}

static inline uint64_t sl_read64(const uint8_t *p) {
    return get_le32(p) | ((uint64_t)get_le32(p + 4) << 32);
}

static inline void sl_wipe(void *p, size_t n) {
    volatile uint8_t *data = p;
    while (n--) *data++ = 0;
}

static inline bool sl_load_profile(const char *path, sl_config *cfg) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t buf[56];
    bool ok = fread(buf, 1, sizeof buf, f) == sizeof buf && fgetc(f) == EOF &&
              !ferror(f) && !memcmp(buf, "WUSTEAM1", 8) && sl_read64(buf + 8);
    fclose(f);
    if (ok) {
        cfg->device_id = sl_read64(buf + 8);
        cfg->steamid = sl_read64(buf + 16);
        memcpy(cfg->secret, buf + 24, 32);
        cfg->secret_len = 32;
    }
    sl_wipe(buf, sizeof buf);
    return ok;
}
