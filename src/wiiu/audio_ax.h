// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Open/close when no decoder producer is running. A successful open owns a
// pair of voices until close. On failure it releases everything it acquired.
enum AxAudioStatus {
    AX_AUDIO_OK, AX_AUDIO_FORMAT, AX_AUDIO_RENDERER, AX_AUDIO_VOICES,
    AX_AUDIO_ROUTING, AX_AUDIO_CALLBACK
};
enum AxAudioStatus audio_ax_open(unsigned rate, unsigned channels, unsigned queue_ms);
void audio_ax_submit(const int16_t *pcm, unsigned frames, unsigned gain);
void audio_ax_close(void);
