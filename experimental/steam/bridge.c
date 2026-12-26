// SPDX-License-Identifier: MIT
#include "bridge.h"
#include <string.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "callbacks require lock-free unsigned atomics");

static void queue_init(BridgeQueue *q, void *memory, size_t bytes)
{
    q->storage = memory;
    q->capacity = bytes / 2;
    atomic_init(&q->written, 0);
    atomic_init(&q->consumed, 0);
    atomic_init(&q->drops, 0);
}

bool bridge_init(SteamBridge *b, void *video, size_t video_bytes,
                 void *audio, size_t audio_bytes)
{
    if (!b || !video || !audio || video_bytes < 8 || audio_bytes < 2)
        return false;
    queue_init(&b->video, video, video_bytes);
    queue_init(&b->audio, audio, audio_bytes);
    b->colorspace = b->generation = 0;
    b->width = b->height = 0;
    b->audio_enabled = false;
    b->first_ms = b->ready_ms = 0;
    atomic_init(&b->needs_keyframe, 0);
    return true;
}

static bool push(BridgeQueue *q, const uint8_t *data, size_t len,
                 unsigned space, unsigned generation, int width, int height, bool keyframe, uint64_t first, uint64_t ready)
{
    unsigned w = atomic_load_explicit(&q->written, memory_order_relaxed);
    unsigned r = atomic_load_explicit(&q->consumed, memory_order_acquire);
    if (!data || !len || len > q->capacity || w - r >= 2)
        return false;
    uint8_t *dest = q->storage + (w & 1u) * q->capacity;
    memcpy(dest, data, len);
    q->packets[w & 1u] = (BridgePacket){dest, len, space, generation, width, height, first, ready, keyframe};
    atomic_store_explicit(&q->written, w + 1, memory_order_release);
    return true;
}

const BridgePacket *bridge_peek(BridgeQueue *q)
{
    unsigned r = atomic_load_explicit(&q->consumed, memory_order_relaxed);
    if (r == atomic_load_explicit(&q->written, memory_order_acquire))
        return NULL;
    return &q->packets[r & 1u];
}

void bridge_release(BridgeQueue *q)
{
    unsigned r = atomic_load_explicit(&q->consumed, memory_order_relaxed);
    atomic_store_explicit(&q->consumed, r + 1, memory_order_release);
}

static void video_colorspace(void *ctx, int space)
{
    SteamBridge *b = ctx;
    b->colorspace = space;
    b->generation++;
}

static void video_start(void *ctx, int codec, int width, int height)
{
    SteamBridge *b = ctx;
    bool ok = codec == SL_CODEC_H264 && width > 0 && width <= 1920 &&
              height > 0 && height <= 1080 && !((width | height) & 1);
    b->width = ok ? width : 0;
    b->height = ok ? height : 0;
    atomic_store(&b->needs_keyframe, ok);
}

// Check Annex B framing only. The decoder must validate the access unit.
static bool annex_b(const uint8_t *p, size_t n)
{
    if (!p || n < 4 || p[0] || p[1]) return false;
    return p[2] == 1 || (n >= 5 && !p[2] && p[3] == 1);
}

static void video_timing(void *ctx, uint64_t first, uint64_t ready)
{
    SteamBridge *b = ctx;
    b->first_ms = first;
    b->ready_ms = ready;
}

static void video_frame(void *ctx, const uint8_t *p, size_t n, bool key)
{
    SteamBridge *b = ctx;
    if (!b->width || n > b->video.capacity || !annex_b(p, n) ||
        (!key && atomic_load(&b->needs_keyframe)) ||
        !push(&b->video, p, n, b->colorspace, b->generation, b->width, b->height, key, b->first_ms, b->ready_ms)) {
        atomic_fetch_add_explicit(&b->video.drops, 1, memory_order_relaxed);
        if (b->width) atomic_store(&b->needs_keyframe, 1);
        return;
    }
    if (key) atomic_store(&b->needs_keyframe, 0);
}

static void audio_start(void *ctx, int codec, int rate, int channels)
{
    SteamBridge *b = ctx;
    b->audio_enabled = codec == SL_CODEC_OPUS && rate == 48000 && channels == 2;
}

static void audio_frame(void *ctx, const uint8_t *p, size_t n)
{
    SteamBridge *b = ctx;
    if (!b->audio_enabled || !push(&b->audio, p, n, 0, 0, 0, 0, false, 0, 0))
        atomic_fetch_add_explicit(&b->audio.drops, 1, memory_order_relaxed);
}

sl_callbacks bridge_callbacks(SteamBridge *b)
{
    return (sl_callbacks){
        .ctx = b, .video_colorspace = video_colorspace, .video_start = video_start, .video_timing = video_timing, .video_frame = video_frame,
        .audio_start = audio_start, .audio_frame = audio_frame
    };
}
