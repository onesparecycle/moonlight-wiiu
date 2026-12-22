#include "util.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __WIIU__
#include <coreinit/time.h>
#endif

#ifdef __WIIU__
uint64_t now_ms(void) { return OSTicksToMilliseconds(OSGetSystemTime()); }
uint32_t stream_timestamp(void) {
    return (uint32_t)(OSTicksToMicroseconds(OSGetSystemTime()) * 65536ull / 1000000ull);
}
#else
uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t) ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* 16.16 fixed-point seconds of the monotonic clock, truncated to 32 bits. */
uint32_t stream_timestamp(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t) (((uint64_t) ts.tv_sec << 16) + ((uint64_t) ts.tv_nsec * 65536 / 1000000000));
}

#endif
static uint32_t crc_table[256];

uint32_t crc32c(const uint8_t *data, size_t len) {
    if (!crc_table[1]) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0x82F63B78u : c >> 1;
            crc_table[i] = c;
        }
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) c = crc_table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// Keep protocol strings, host details and pairing data out of every log.
void logf_(const char *fmt, ...) { (void)fmt; }
