// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { TRIAL_OFF = -2, TRIAL_WAITING = -1, TRIAL_WARMUP = 15, TRIAL_SECONDS = 60,
       TRIAL_TOTAL = TRIAL_WARMUP + TRIAL_SECONDS, TRIAL_US = TRIAL_SECONDS * 1000000 };

typedef struct {
  uint32_t duration_us, frames, p50_us, p95_us, p99_us, worst_us;
  uint32_t gap33, gap50, gap100, drops, errors, trims, lost;
  uint32_t slow_run, missed_peak; // consecutive slow draws and estimated missing slots at 60 Hz
  uint32_t bins[TRIAL_SECONDS];
  // Local evidence for Doctor and calibration, including the pre-trial interval.
  uint32_t video_draws, audio_blocks, mean_display_us, mean_audio_us;
  bool have_display_queue, have_audio_queue;
  int width, height, fps, bitrate;
  bool logged, sd_error, limited;
} TrialResult;

// Only the main menu reads the final result after the writer has joined.
const TrialResult *metrics_last_trial(void);
// Quick controls use only the progress counter and a queued restart request.
int metrics_trial_progress(void);
void metrics_restart_trial(void);
