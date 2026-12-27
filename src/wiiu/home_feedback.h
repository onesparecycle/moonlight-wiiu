// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "metrics.h"

// Serialize numbers explicitly because the Wii U CPU is big endian.
// Called by the control thread, never the decoder, audio or render threads.
static inline bool home_feedback_pack(LiveWindow w, uint32_t trial, uint32_t *last, unsigned char *out) {
    if (!trial || !w.window || w.window<=*last || !w.submitted) return false;
    const uint32_t fields[] = {1, trial, w.window, w.fps, w.p95_us, w.queue_us,
        w.audio_ms, w.drops, w.errors, w.loss, w.decoded, w.assembly_us, w.draw_us, w.span_ms};
    _Static_assert(sizeof fields==56,"Home feedback wire size");
    for (unsigned i=0; i<14; ++i)
        for (unsigned j=0; j<4; ++j) out[4*i+j]=(unsigned char)(fields[i]>>(8*j));
    *last=w.window;
    return true;
}
