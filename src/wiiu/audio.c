/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2017 Iwan Timmer
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Moonlight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Moonlight; if not, see <http://www.gnu.org/licenses/>.
 */

#include "wiiu.h"
#include "metrics.h"
#include "quick.h"
#include "audio_ax.h"
#include <stdlib.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_audio.h>

#include <stdio.h>
#include <opus/opus_multistream.h>

static OpusMSDecoder* decoder;
static short* pcmBuffer;
static bool primed, using_ax;
static int samplesPerFrame;
static SDL_AudioDeviceID dev;
static int channelCount;
static uint32_t bytesPerSecond, queueLimit;
static void sdl_renderer_cleanup(void);

static int sdl_renderer_init(int audioConfiguration, POPUS_MULTISTREAM_CONFIGURATION opusConfig, void* context, int arFlags) {
  int rc;
  decoder = opus_multistream_decoder_create(opusConfig->sampleRate, opusConfig->channelCount, opusConfig->streams, opusConfig->coupledStreams, opusConfig->mapping, &rc);

  if (!decoder) {
    metrics_event("opus_init_error", rc);
    return -1;
  }
  channelCount = opusConfig->channelCount;
  samplesPerFrame = opusConfig->samplesPerFrame;
  pcmBuffer = malloc(sizeof(short) * channelCount * samplesPerFrame);
  if (pcmBuffer == NULL) {
    metrics_event("audio_alloc_error", 1);
    sdl_renderer_cleanup();
    return -1;
  }

  if (wiiu_audio_ax) {
    enum AxAudioStatus status=audio_ax_open(opusConfig->sampleRate,channelCount,media_config.audio_queue_ms);
    if (status==AX_AUDIO_OK) {
      using_ax=true;
      metrics_event("audio_backend_ax",1);
      return 0;
    }
    metrics_event("audio_ax_fallback",status);
  }

  SDL_AudioSpec want, have;
  SDL_zero(want);
  want.freq = opusConfig->sampleRate;
  want.format = AUDIO_S16SYS; // Opus writes native-endian signed samples.
  want.channels = opusConfig->channelCount;
  want.samples = media_config.audio_samples;

  dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_SAMPLES_CHANGE);
  if (dev == 0) {
    printf("Failed to open audio: %s\n", SDL_GetError());
    metrics_event("sdl_open_error", 1);
    sdl_renderer_cleanup();
    return -1;
  }

  metrics_event("audio_backend_ax",0);
  primed = false;
  bytesPerSecond = have.freq * have.channels * sizeof(short);
  queueLimit = (uint64_t)bytesPerSecond * media_config.audio_queue_ms / 1000;
  // A tiny cap combined with a large SDL period would cause constant starvation.
  uint32_t minBytes = 2 * have.samples * have.channels * sizeof(short);
  if (queueLimit && queueLimit < minBytes)
    queueLimit = minBytes;
  metrics_event("audio_period_samples", have.samples);
  metrics_event("audio_rate_hz", have.freq);
  metrics_event("audio_limit_ms", (uint64_t)queueLimit * 1000 / bytesPerSecond);
  SDL_PauseAudioDevice(dev, 0);

  return 0;
}

static void sdl_renderer_cleanup(void) {
  if (using_ax) {
    audio_ax_close();
    using_ax=false;
  }
  if (decoder != NULL) {
    opus_multistream_decoder_destroy(decoder);
    decoder = NULL;
  }

  if (pcmBuffer != NULL) {
    free(pcmBuffer);
    pcmBuffer = NULL;
  }

  if (dev != 0) {
    SDL_CloseAudioDevice(dev);
    dev = 0;
  }
}

static void sdl_renderer_decode_and_play_sample(char* data, int length) {
  int decodeLen = opus_multistream_decode(decoder, (const unsigned char*)data, length, pcmBuffer, samplesPerFrame, 0);
  if (decodeLen > 0) {
    if (using_ax) {
      audio_ax_submit(pcmBuffer,decodeLen,quick_volume());
      return;
    }
    uint32_t bytes = decodeLen * channelCount * sizeof(short);
    uint32_t queued = SDL_GetQueuedAudioSize(dev);
    if (primed && !queued) metrics_event("audio_queue_empty", 1);
    // Always decode Opus to keep predictor state. Drop only the surplus PCM
    // packet rather than emptying the device queue and causing an underrun.
    bool trimmed = queueLimit && queued + bytes > queueLimit;
    if (!trimmed) {
      int gain = quick_volume();
      if (gain != 100) {
        for (int i = 0; i < decodeLen * channelCount; ++i)
          pcmBuffer[i] = (short)((int)pcmBuffer[i] * gain / 100);
      }
      if (SDL_QueueAudio(dev, pcmBuffer, bytes) != 0)
        metrics_event("sdl_queue_error", 1);
      else {
        primed = true;
        queued += bytes;
      }
    }
    metrics_audio((uint64_t)queued * 1000 / bytesPerSecond, trimmed);
  } else {
    metrics_event("opus_decode_error", decodeLen);
  }
}

AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu = {
  .init = sdl_renderer_init,
  .cleanup = sdl_renderer_cleanup,
  .decodeAndPlaySample = sdl_renderer_decode_and_play_sample,
  .capabilities = CAPABILITY_SUPPORTS_ARBITRARY_AUDIO_DURATION,
};
