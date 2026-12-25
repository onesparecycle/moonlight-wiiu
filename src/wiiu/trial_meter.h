// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "trial.h"
#include <stdlib.h>

// Single owner, the existing telemetry worker. Allow >120 draws/s without
// touching the stack or allocating at run time. Sort once, on disconnect.
typedef struct {
  TrialResult result;
  uint64_t start_us, last_us;
  uint32_t consecutive;
  uint32_t intervals[8192];
} TrialMeter;

static inline void trial_reset(TrialMeter *m)
{
  m->start_us=m->last_us=0;
  m->consecutive=0;
  m->result=(TrialResult){0}; // old intervals beyond the new count are ignored
}

static inline bool trial_inside(const TrialMeter *m, uint64_t us)
{
  return m->start_us && us>=m->start_us && us-m->start_us<TRIAL_US;
}

static inline int trial_elapsed(const TrialMeter *m, uint64_t us)
{
  if (!m->start_us) return TRIAL_WAITING;
  uint64_t origin=m->start_us-TRIAL_WARMUP*1000000;
  uint64_t seconds=us>origin ? (us-origin)/1000000 : 0;
  return seconds<TRIAL_TOTAL ? (int)seconds : TRIAL_TOTAL;
}

static inline void trial_gap(TrialResult *r, uint32_t gap)
{
  if (gap>r->worst_us) r->worst_us=gap;
  r->gap33+=gap>33333;
  r->gap50+=gap>50000;
  r->gap100+=gap>100000;
}

static inline void trial_present(TrialMeter *m, uint64_t us)
{
  if (!m->start_us) {
    m->start_us=us+TRIAL_WARMUP*1000000;
    m->last_us=m->start_us;
  }
  if (!trial_inside(m,us)) return;
  TrialResult *r=&m->result;
  if (us<m->last_us) { ++r->lost; return; }
  uint32_t gap=(uint32_t)(us-m->last_us);
  trial_gap(r,gap);
  if (r->frames) {
    // Only intervals between actual draws. Round to the nearest 60 Hz slot.
    m->consecutive=gap>=25000 ? m->consecutive+1 : 0;
    if (m->consecutive>r->slow_run) r->slow_run=m->consecutive;
    uint32_t slots=(uint32_t)(((uint64_t)gap*60+500000)/1000000);
    if (slots>1 && slots-1>r->missed_peak) r->missed_peak=slots-1;
    if (r->frames<=sizeof m->intervals/sizeof *m->intervals)
      m->intervals[r->frames-1]=gap;
    else ++r->lost;
  }
  ++r->bins[(us-m->start_us)/1000000];
  ++r->frames;
  m->last_us=us;
}

static inline int trial_order(const void *a, const void *b)
{
  uint32_t x=*(const uint32_t *)a, y=*(const uint32_t *)b;
  return (x>y)-(x<y);
}

// Use [start, end). Silence at either edge belongs in worst and gap counts,
// never in inter-frame percentiles. Idle tails must not inflate average FPS.
static inline TrialResult trial_finish(TrialMeter *m, uint64_t stop_us)
{
  TrialResult r=m->result;
  if (!m->start_us || stop_us<=m->start_us) return r;
  uint64_t elapsed=stop_us-m->start_us;
  r.duration_us=elapsed<TRIAL_US ? (uint32_t)elapsed : TRIAL_US;
  uint64_t end=m->start_us+r.duration_us;
  if (end>=m->last_us) trial_gap(&r,(uint32_t)(end-m->last_us));
  else ++r.lost;
  if (r.frames>1 && r.frames-1<=sizeof m->intervals/sizeof *m->intervals) {
    size_t n=r.frames-1;
    qsort(m->intervals,n,sizeof *m->intervals,trial_order);
    r.p50_us=m->intervals[(n*50-1)/100];
    r.p95_us=m->intervals[(n*95-1)/100];
    r.p99_us=m->intervals[(n*99-1)/100];
  }
  return r;
}
