#pragma once

#include <Limelight.h>
#include <stdbool.h>
#include <stdint.h>

// Main thread only. Stop after all producer threads have exited.
// overlay = off/compact/detailed, logs = off/summary/per-frame (0/1/2).
void metrics_start(int overlay, int logs, int width, int height, int fps,
                   int bitrate, int packet_size);
// Main thread, before joining workers. Freeze the trial but keep logging
// diagnostics during shutdown. Repeated calls keep the first cutoff.
void metrics_end_playback(void);
void metrics_stop(void);
void metrics_draw(bool drc);

// Mutex-protected snapshot for main and control threads. No callback does network I/O.
typedef struct {
  uint32_t window,fps,decode_us,p95_us,draw_us,queue_us,audio_ms,drops,errors,loss;
  uint32_t submitted,decoded,assembly_us,span_ms;
} LiveWindow;
LiveWindow metrics_window(void);

uint64_t metrics_us(void);
// Capture start_ms via LiGetMillis(), start_us via metrics_us() on submission.
// status = 0 decoded, 1 oversize, 2 decoder error, 3 backlog resync, 4 pending.
void metrics_decode(PDECODE_UNIT du, uint64_t start_ms, uint64_t start_us, int status);
// Called only by the Steam decoder worker immediately before submission.
void metrics_steam_pending(unsigned pending);
void metrics_drop(uint32_t count);
void metrics_present(uint32_t frame_number, uint64_t begin, uint64_t ready, uint32_t held_us, unsigned stale);
void metrics_audio(uint32_t queued_ms, bool trimmed);
void metrics_input(bool fresh);
// Only literal machine-readable labels; never pass user strings or credentials.
void metrics_event(const char *event, int value);
