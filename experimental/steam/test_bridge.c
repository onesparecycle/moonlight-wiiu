// SPDX-License-Identifier: MIT
#include "bridge.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    SteamBridge b;
    uint8_t video[16], audio[8];
    assert(!bridge_init(&b, video, 7, audio, sizeof(audio)));
    assert(bridge_init(&b, video, sizeof(video), audio, sizeof(audio)));
    sl_callbacks cb = bridge_callbacks(&b);
    uint8_t key[] = {0, 0, 0, 1, 0x65, 1, 2, 3};
    uint8_t delta[] = {0, 0, 1, 0x41, 5};
    uint8_t big[] = {0, 0, 0, 1, 0x65, 1, 2, 3, 4};
    assert(!bridge_peek(&b.video));
    cb.video_start(cb.ctx, 999, 854, 480);
    cb.video_frame(cb.ctx, key, sizeof(key), true);
    cb.video_start(cb.ctx, SL_CODEC_H264, 853, 480);
    cb.video_frame(cb.ctx, key, sizeof(key), true);
    assert(!bridge_peek(&b.video) && b.video.drops == 2);

    cb.video_start(cb.ctx, SL_CODEC_H264, 854, 480);
    cb.video_frame(cb.ctx, delta, sizeof(delta), false);
    cb.video_frame(cb.ctx, key, 4, true); // Start code without a NAL
    cb.video_frame(cb.ctx, big, sizeof(big), true);
    assert(b.needs_keyframe && b.video.drops == 5 && !bridge_peek(&b.video));
    cb.video_timing(cb.ctx, 100, 103);
    cb.video_frame(cb.ctx, key, sizeof(key), true);
    const BridgePacket *p = bridge_peek(&b.video);
    assert(p && p->keyframe && p->width == 854 && p->height == 480);
    assert(p->first_ms == 100 && p->ready_ms == 103);
    assert(!b.needs_keyframe && p->len == sizeof(key));
    key[7] = 77; // Reuse the network buffer immediately
    cb.video_frame(cb.ctx, delta, sizeof(delta), false);
    cb.video_frame(cb.ctx, delta, sizeof(delta), false); // Full queue
    assert(b.needs_keyframe && b.video.drops == 6 && p->data[7] == 3);
    bridge_release(&b.video);
    cb.video_frame(cb.ctx, delta, sizeof(delta), false); // Free slot, broken chain
    assert(b.needs_keyframe && b.video.drops == 7);
    cb.video_frame(cb.ctx, key, sizeof(key), true);
    assert(!b.needs_keyframe && !bridge_peek(&b.video)->keyframe);
    bridge_release(&b.video);
    assert(bridge_peek(&b.video)->data[7] == 77);
    bridge_release(&b.video);
    assert(!bridge_peek(&b.video));

    uint8_t opus[] = {0xfc, 0xff, 0xfe};
    cb.audio_start(cb.ctx, SL_CODEC_OPUS, 44100, 2);
    cb.audio_frame(cb.ctx, opus, sizeof(opus));
    cb.audio_start(cb.ctx, SL_CODEC_OPUS, 48000, 1);
    cb.audio_frame(cb.ctx, opus, sizeof(opus));
    cb.audio_start(cb.ctx, SL_CODEC_OPUS, 48000, 2);
    cb.audio_frame(cb.ctx, NULL, 0);
    cb.audio_frame(cb.ctx, big, sizeof(big));
    assert(!bridge_peek(&b.audio) && b.audio.drops == 4);
    // Exercise unsigned counter rollover in a quiescent queue.
    b.audio.written = b.audio.consumed = UINT_MAX;
    cb.audio_frame(cb.ctx, opus, sizeof(opus));
    p = bridge_peek(&b.audio);
    assert(p && p->len == sizeof(opus) && !memcmp(p->data, opus, sizeof(opus)));
    opus[0] = 0;
    cb.audio_frame(cb.ctx, opus, sizeof(opus));
    cb.audio_frame(cb.ctx, opus, sizeof(opus));
    assert(p->data[0] == 0xfc && b.audio.drops == 5 && !b.needs_keyframe);
    bridge_release(&b.audio);
    assert(bridge_peek(&b.audio)->data[0] == 0);
    bridge_release(&b.audio);
    assert(!bridge_peek(&b.audio));
    puts("PASS Steam callback ABI, H.264 framing, Opus format, ownership, overflow, recovery and rollover");
    return 0;
}
