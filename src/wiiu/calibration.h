// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "trial.h"
#include "../config.h"

// Compare full 60-second windows of the same moving Desktop scene. Smaller
// queue times are a proxy only. No client statistic measures the display.
enum { TUNE_SMOOTH, TUNE_RESPONSIVE, TUNE_QUALITY, TUNE_COUNT };
static const int tune_rates[]={3000,3500,5000};

static inline void tune_profile(PCONFIGURATION c,int preset)
{
    c->stream.width=854;
    c->stream.height=480;
    c->stream.fps=60;
    c->stream.bitrate=tune_rates[preset];
    c->stream.audioConfiguration=AUDIO_CONFIGURATION_STEREO;
    c->audio_ax=0;
    c->audio_samples=preset==TUNE_RESPONSIVE ? 512 : 1024;
    c->audio_queue_ms=preset==TUNE_RESPONSIVE ? 40 : 60;
    c->input_poll_ms=preset==TUNE_RESPONSIVE ? 4 : 8;
    c->latest_frame=preset==TUNE_RESPONSIVE;
    c->display_age_ms=c->backlog_ms=c->adaptive_poll=0;
}

static inline bool tune_matches(const TrialResult *r,int id)
{
    return r && id>=0 && id<TUNE_COUNT && r->width==854 && r->height==480 &&
        r->fps==60 && r->bitrate==tune_rates[id] && r->duration_us==TRIAL_US;
}

static inline bool tune_steady(const TrialResult *r)
{
    return r && r->fps==60 && r->duration_us==TRIAL_US && r->frames>=3594 && r->frames<=3606 &&
        r->p95_us && r->p95_us<=20000 && r->p99_us>=r->p95_us && r->p99_us<=22000 &&
        r->worst_us>=r->p99_us && r->worst_us<30000 && !r->gap33 && !r->drops && r->slow_run<2 &&
        !r->gap50 && !r->lost && !r->errors && !r->trims && !r->sd_error &&
        r->have_audio_queue && r->have_display_queue && r->audio_blocks;
}

static inline bool tune_pass(const TrialResult *r,int id)
{
    return tune_matches(r,id) && tune_steady(r);
}

static inline int tune_best(const TrialResult results[TUNE_COUNT],int goal)
{
    int best=-1;
    uint64_t score=UINT64_MAX;
    for (int i=0;i<TUNE_COUNT;i++) {
        const TrialResult *r=results+i;
        if (!tune_pass(r,i)) continue;
        uint64_t cost;
        if (goal==TUNE_QUALITY) cost=5000-tune_rates[i];
        else if (goal==TUNE_RESPONSIVE)
            cost=(uint64_t)r->mean_display_us+r->mean_audio_us+(i==TUNE_RESPONSIVE ? 2000 : 4000);
        else cost=r->p95_us+(uint64_t)r->worst_us+((uint64_t)r->gap33+r->drops)*10000;
        if (cost<score) { best=i; score=cost; }
    }
    return best;
}
