// SPDX-License-Identifier: MIT
// Stress both queues with immediate network buffer reuse. Host only.
#include "bridge.h"
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>

enum { COUNT = 100000, SIZE = 256 };
static SteamBridge bridge;
static atomic_bool finished;
static uint8_t video[SIZE * 2], audio[SIZE * 2];

static void *send_frames(void *unused) {
    (void)unused;
    sl_callbacks cb = bridge_callbacks(&bridge);
    cb.video_start(cb.ctx, SL_CODEC_H264, 854, 480);
    cb.audio_start(cb.ctx, SL_CODEC_OPUS, 48000, 2);
    uint8_t packet[SIZE];
    for (unsigned i = 1; i <= COUNT; ++i) {
        memset(packet, (int)(i & 255), sizeof(packet));
        memcpy(packet, "\0\0\1\x65", 4);
        put_le32(packet + 4, i);
        cb.video_frame(cb.ctx, packet, sizeof(packet), true);
        packet[0] = 0xfc;
        cb.audio_frame(cb.ctx, packet, sizeof(packet));
        if ((i & 63) == 0) sched_yield();
    }
    atomic_store(&finished, true);
    return NULL;
}

static void *receive_frames(void *arg) {
    BridgeQueue *q = arg;
    unsigned previous = 0, accepted = 0;
    for (;;) {
        bool done = atomic_load(&finished);
        const BridgePacket *p = bridge_peek(q);
        if (!p) {
            if (done) break;
            sched_yield();
            continue;
        }
        assert(p->len == SIZE && p->data[0] == (q == &bridge.audio ? 0xfc : 0));
        unsigned seq = get_le32(p->data + 4);
        assert(seq > previous && seq <= COUNT);
        if ((seq & 31) == 0) sched_yield();
        for (size_t j = 8; j < SIZE; ++j) assert(p->data[j] == (uint8_t)seq);
        previous = seq;
        ++accepted;
        bridge_release(q);
    }
    assert(accepted > 0 && accepted + atomic_load(&q->drops) == COUNT);
    return NULL;
}

int main(void) {
    assert(bridge_init(&bridge, video, sizeof(video), audio, sizeof(audio)));
    pthread_t v, a, network;
    assert(!pthread_create(&v, NULL, receive_frames, &bridge.video));
    assert(!pthread_create(&a, NULL, receive_frames, &bridge.audio));
    assert(!pthread_create(&network, NULL, send_frames, NULL));
    assert(!pthread_join(network, NULL));
    assert(!pthread_join(v, NULL));
    assert(!pthread_join(a, NULL));
    puts("PASS 200000 synthetic submissions accounted for, including drops");
    return 0;
}
