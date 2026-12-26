// SPDX-License-Identifier: GPL-3.0-or-later
#include "steam.h"
#include "wiiu.h"
#include "metrics.h"
#include "steam_pad.h"
#include "discovery.h"
#include "profile.h"
#include "bridge.h"
#include <SDL2/SDL_thread.h>
#include <SDL2/SDL_timer.h>
#include <h264/stream.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

extern int disable_gamepad;

// One owner per stream. The network producer never calls GX2 or the decoder.
// Publish the session pointer with ready. Only the main thread destroys it,
// after the input reader and the media worker have both stopped.
static struct {
    sl_config cfg;
    SteamBridge bridge;
    void *video, *audio;
    SDL_Thread *thread, *audio_thread;
    sl_session *net;
    atomic_int stop, ready, done;
    bool input, relay, decoder, sound;
    const char *failure;
    int width, height;
    unsigned frame;
    bool wait_idr;
} s;

static bool report(const char *msg) {
    is_error = msg != NULL;
    snprintf(message_buffer, sizeof message_buffer, "%s", msg ? msg : "Steam session ended.");
    return false;
}

static void rumble(void *unused, uint16_t low, uint16_t high, uint32_t duration) {
    (void)unused;
    (void)duration;
    wiiu_rumble(0, low, high);
}

static bool decode(const BridgePacket *p) {
    if (s.wait_idr && !p->keyframe) return false;
    if (p->keyframe) {
        int32_t w = 0, h = 0;
        // Only submit frames that fit the negotiated, macroblock-aligned
        // surface. A Steam host can choose a different size from the request.
        if (H264DECGetImageSize(p->data, p->len, 0, &w, &h) ||
            w <= 0 || h <= 0 || w > ((p->width + 15) & ~15) ||
            h > ((p->height + 15) & ~15)) {
            s.failure = "Steam needs H.264 with matching video dimensions. Disable HEVC.";
            return false;
        }
    }
    if (!s.decoder) {
        s.width = p->width;
        s.height = p->height;
        metrics_event("steam_width", s.width);
        metrics_event("steam_height", s.height);
        if (decoder_callbacks_wiiu.setup(VIDEO_FORMAT_H264, s.width, s.height, s.cfg.fps, NULL, 0)) {
            s.failure = "Cannot start the Wii U H.264 decoder. Try 480p.";
            return false;
        }
        s.decoder = true;
    }
    if (p->width != s.width || p->height != s.height) {
        s.failure = "Steam changed video size. Set a fixed host resolution and retry.";
        return false;
    }
    LENTRY entry = {.length = (int)p->len, .data = (char *)p->data};
    // Transfer durations between clock domains, never absolute timestamps.
    uint64_t now = LiGetMillis(), network_now = now_ms();
    uint64_t age = p->ready_ms && network_now >= p->ready_ms ? network_now - p->ready_ms : 0;
    uint64_t assembly = p->first_ms && p->ready_ms >= p->first_ms ? p->ready_ms - p->first_ms : 0;
    uint64_t queued = now >= age ? now - age : 0;
    unsigned outstanding = atomic_load(&s.bridge.video.written) - atomic_load(&s.bridge.video.consumed);
    metrics_steam_pending(outstanding ? outstanding - 1 : 0);
    media_config.color.steam_space = p->colorspace;
    media_config.color.steam_generation = p->generation;
    DECODE_UNIT du = {
        .frameNumber = (int)++s.frame, .frameType = p->keyframe ? FRAME_TYPE_IDR : FRAME_TYPE_PFRAME,
        .receiveTimeMs = queued >= assembly ? queued - assembly : 0, .enqueueTimeMs = queued, .fullLength = entry.length, .bufferList = &entry
    };
    s.wait_idr = decoder_callbacks_wiiu.submitDecodeUnit(&du) != DR_OK;
    if (s.wait_idr) atomic_store(&s.bridge.needs_keyframe, 1);
    return !s.wait_idr;
}

// Audio has its own single consumer so decoder submission or presentation
// stalls cannot hold up draining the network callback's two-slot audio queue.
// Bound each pass even if the bridge capacity grows in the future.
static int audio_media(void *unused) {
    (void)unused;
    while (!atomic_load(&s.stop)) {
        unsigned drained = 0;
        const BridgePacket *p;
        while (drained < 4 && !atomic_load(&s.stop) && (p = bridge_peek(&s.bridge.audio))) {
            audio_callbacks_wiiu.decodeAndPlaySample((char *)p->data, (int)p->len);
            bridge_release(&s.bridge.audio);
            ++drained;
        }
        if (!drained) SDL_Delay(1);
    }
    return 0;
}

static int media(void *unused) {
    (void)unused;
    int port = 0;
    uint8_t key[32] = {0};
    size_t len = 0;
    char detail[256] = {0};
    sl_callbacks cb = bridge_callbacks(&s.bridge);
    if (media_config.rumble) cb.rumble = rumble;
    int rc = request_stream(&s.cfg, s.cfg.host, &port, key, &len, detail, sizeof detail, &s.stop);
    if (!rc && !atomic_load(&s.stop))
        s.net = session_start(&s.cfg, s.cfg.host, port, key, len, &cb);
    sl_wipe(key, sizeof key);
    sl_wipe(s.cfg.secret, sizeof s.cfg.secret);
    if (!s.net) {
        if (!atomic_load(&s.stop))
            s.failure = "Steam did not start. Check Remote Play, pairing and UDP 27036.";
        goto done;
    }
    OPUS_MULTISTREAM_CONFIGURATION stereo = {
        .sampleRate = 48000, .channelCount = 2, .streams = 1,
        .coupledStreams = 1, .samplesPerFrame = 5760, .mapping = {0, 1}
    };
    s.sound = audio_callbacks_wiiu.init(AUDIO_CONFIGURATION_STEREO, &stereo, NULL, 0) == 0;
    if (!s.sound) metrics_event("steam_audio_unavailable", 1);
    else if (!(s.audio_thread = SDL_CreateThreadWithStackSize(audio_media, "SteamAudio", 256 * 1024, NULL))) {
        // Audio is optional. Undo successful init and continue the video stream.
        audio_callbacks_wiiu.cleanup();
        s.sound = false;
        metrics_event("steam_audio_unavailable", 1);
    }
    uint64_t deadline = now_ms() + 20000, next_request = 0;
    s.wait_idr = true;
    while (!atomic_load(&s.stop)) {
        uint64_t now = now_ms();
        if (session_phase(s.net) == SL_PHASE_ENDED || now >= deadline) {
            s.failure = session_activity(s.net) == SL_ACTIVITY_SECURE_DESKTOP ?
                "Steam cannot capture a locked desktop. Unlock the host and retry." :
                "Steam stopped sending video. Check H.264 and the host connection.";
            break;
        }
        if (now >= next_request && atomic_load(&s.bridge.needs_keyframe)) {
            session_request_keyframe(s.net);
            next_request = now + 200;
        }
        const BridgePacket *v = bridge_peek(&s.bridge.video);
        if (v) {
            if (decode(v)) {
                deadline = now + 10000;
                atomic_store(&s.ready, 1);
            }
            bridge_release(&s.bridge.video);
            if (s.failure) break;
        }
        if (!v) SDL_Delay(1);
    }
done:
    atomic_store(&s.done, 1);
    return 0;
}

bool steam_begin(const CONFIGURATION *c) {
    if (!sl_lan_address(c->address) || c->stream.streamingRemotely == STREAM_CFG_REMOTE)
        return report("Steam needs a private LAN IPv4 host and Remote set to No or Auto.");
    memset(&s, 0, sizeof s);
    atomic_init(&s.stop, 0);
    atomic_init(&s.ready, 0);
    atomic_init(&s.done, 0);
    char path[sizeof c->key_dir + 64];
    snprintf(path, sizeof path, "%s/steam-%s.bin", c->key_dir, c->address);
    if (!sl_load_profile(path, &s.cfg))
        return report("Steam pairing missing. Run steam-pair on a PC, then copy its file to keys/.");
    strcpy(s.cfg.host, c->address); // Validated dotted decimal IPv4, at most 15 chars.
    s.cfg.width = c->stream.width;
    s.cfg.height = c->stream.height;
    s.cfg.fps = c->stream.fps;
    s.cfg.bitrate_kbps = c->stream.bitrate;
    s.relay = c->dsu && !c->viewonly;
    s.cfg.no_input = c->viewonly || s.relay || disable_gamepad;
    wiiu_media_options(c->input_poll_ms, c->audio_samples, c->audio_queue_ms,
                       c->gamepad_only, c->latest_frame, c->viewonly || s.relay,
                       c->rumble && !s.cfg.no_input);
    media_config.color = (video_color_config_t){
        .chroma_linear = c->chroma_linear,
        .steam = true, .levels = c->video_levels, .matrix = c->video_matrix,
    };
    metrics_start(c->overlay, c->logs, s.cfg.width, s.cfg.height, s.cfg.fps, s.cfg.bitrate_kbps, 0);
    metrics_event("steam", 1);
    metrics_event("dsu", s.relay);
    s.video = malloc(1024 * 1024);
    s.audio = malloc(8192);
    if (!bridge_init(&s.bridge, s.video, 1024 * 1024, s.audio, 8192))
        s.failure = "Not enough memory to start Steam.";
    else if (s.relay && !wiiu_start_dsu(c->address, c->dsu_motion))
        s.failure = "DSU unavailable. Check GamePad and UDP 26760.";
    else if (!(s.thread = SDL_CreateThreadWithStackSize(media, "SteamMedia", 512 * 1024, NULL)))
        s.failure = "Cannot start the Steam media thread.";
    else return true;
    steam_end();
    return false;
}

bool steam_tick(void) {
    if (atomic_load(&s.done)) return false;
    if (!atomic_load(&s.ready)) {
        if (wiiu_input_buttons_triggered() & VPAD_BUTTON_B) return false;
        SDL_Delay(4);
        return true;
    }
    if (!s.input) {
        wiiu_proc_set_home_enabled(0);
        wiiu_steam_input(s.net);
        start_input_thread();
        s.input = true;
    }
    wiiu_stream_draw();
    return true;
}

void steam_end(void) {
    metrics_end_playback();
    atomic_store(&s.stop, 1);
    if (s.input) {
        stop_input_thread();
        wiiu_steam_input(NULL);
    }
    if (s.thread) SDL_WaitThread(s.thread, NULL);
    if (s.audio_thread) SDL_WaitThread(s.audio_thread, NULL);
    if (s.net) session_stop(s.net);
    if (s.relay) wiiu_stop_dsu();
    if (s.sound) audio_callbacks_wiiu.cleanup();
    if (s.decoder) decoder_callbacks_wiiu.cleanup();
    if (s.thread) {
        metrics_event("steam_video_drops", atomic_load(&s.bridge.video.drops));
        metrics_event("steam_audio_drops", atomic_load(&s.bridge.audio.drops));
    }
    metrics_stop();
    wiiu_reset_rumble();
    wiiu_proc_set_home_enabled(1);
    free(s.video);
    free(s.audio);
    report(s.failure);
    sl_wipe(&s, sizeof s);
}
