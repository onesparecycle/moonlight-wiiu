// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <string.h>

static inline bool home_capable(bool https, bool paired, bool gfe, const char *version) {
    return https && paired && !gfe && version && strcmp(version, "1") == 0;
}

static inline bool home_tv_request(bool capable, bool enabled, bool pad_only, int w, int h, int fps) {
    return capable && enabled && !pad_only && fps == 60 &&
           ((w == 1280 && h == 720) || (w == 1920 && h == 1080));
}

// A missing response cannot be interpreted as a driver rejection.
static inline int home_tv_result(const char *ack) {
    if (ack && strcmp(ack, "supported") == 0) return 1;
    if (ack && strcmp(ack, "unsupported") == 0) return 0;
    return -1;
}

// Non-secret per-launch correlation label, unrelated to pairing or input keys.
static inline int home_trial_id(const char *text) {
    if (!text || *text<'1' || *text>'9') return 0;
    int result=0;
    for (;*text;++text) {
        if (*text<'0' || *text>'9' || result>(2147483647-(*text-'0'))/10) return 0;
        result=result*10+(*text-'0');
    }
    return result;
}
