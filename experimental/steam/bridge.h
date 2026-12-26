// SPDX-License-Identifier: MIT
#pragma once

#include <stdatomic.h>
#include "session.h"

// One network producer and one consumer per queue. Each queue uses the two
// halves of a caller-owned region. The regions must be disjoint and outlive
// the bridge, the session and all readers. No device or network calls here.
typedef struct {
    const uint8_t *data;
    size_t len;
    unsigned colorspace, generation;
    int width, height;   // Video only
    uint64_t first_ms, ready_ms;
    bool keyframe;       // As reported by the session
} BridgePacket;

typedef struct {
    uint8_t *storage;
    size_t capacity;     // Bytes per slot
    BridgePacket packets[2];
    atomic_uint written, consumed, drops;
} BridgeQueue;

typedef struct {
    BridgeQueue video, audio;
    atomic_uint needs_keyframe;  // Level signal. Rate-limit requests outside callbacks.
    unsigned colorspace, generation;
    int width, height;           // Producer-only negotiation state
    bool audio_enabled;
    uint64_t first_ms, ready_ms;
} SteamBridge;

bool bridge_init(SteamBridge *bridge, void *video, size_t video_bytes,
                 void *audio, size_t audio_bytes);
sl_callbacks bridge_callbacks(SteamBridge *bridge);

// A borrowed packet remains valid until release, even if the producer drops
// incoming packets. Release once per non-null peek before moving to the next.
const BridgePacket *bridge_peek(BridgeQueue *queue);
void bridge_release(BridgeQueue *queue);
