// SPDX-License-Identifier: GPL-3.0-or-later
#include "trial_meter.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>

static TrialMeter m;
static const uint64_t base=UINT64_C(4300000000); // exceeds a 32-bit microsecond clock
static const uint64_t start=base+15000000;
static const uint64_t end=base+75000000;

static void reset(void) {
    trial_reset(&m);
    assert(trial_elapsed(&m,base)==TRIAL_WAITING);
    trial_present(&m,base);
    trial_present(&m,start-1);
    assert(!trial_inside(&m,start-1) && trial_inside(&m,start));
    assert(!trial_inside(&m,end) && trial_elapsed(&m,end+2000000)==75);
}
static TrialResult rate(unsigned num,unsigned den) {
    reset();
    for (uint64_t i=0;;++i) {
        uint64_t at=start+i*1000000*den/num;
        trial_present(&m,at);
        if (at>=end) break;
    }
    return trial_finish(&m,end+5500000);
}
int main(void) {
    TrialResult r=rate(60,1);
    assert(r.frames==3600 && r.duration_us==60000000 && r.worst_us==16667 && r.p99_us==16667);
    for (int i=0;i<60;++i) assert(r.bins[i]==60);
    assert(!r.gap33 && !r.lost);
    r=rate(60000,1001); assert(r.frames==3597 && r.p95_us==16684);
    reset();
    for (int i=0;i<3600;i++)
        if (i!=100 && i!=101 && i!=200) trial_present(&m,start+(uint64_t)i*1000000/60);
    r=trial_finish(&m,end);
    assert(r.missed_peak==2 && r.slow_run==1);
    reset();
    trial_present(&m,start);
    trial_present(&m,start+33333);
    trial_present(&m,start+66666);
    trial_present(&m,start+83333);
    assert(m.result.slow_run==2 && m.result.missed_peak==1);
    r=rate(30,1); assert(r.frames==1800 && !r.gap50 && r.p99_us==33334);
    reset();
    for (int i=0;i<3600;++i) {
        if ((i>=600 && i<660) || i>=3540) continue;
        trial_present(&m,start+(uint64_t)i*1000000/60);
    }
    r=trial_finish(&m,end);
    assert(r.frames==3480 && !r.bins[10] && !r.bins[59]);
    assert(r.worst_us==1016667 && r.gap33==2 && r.gap50==2 && r.gap100==2);
    reset();
    r=trial_finish(&m,end);
    assert(!r.frames && !r.p95_us && r.worst_us==60000000 && r.gap100==1);
    reset();
    trial_present(&m,start+33333);
    trial_present(&m,start+83333);
    trial_present(&m,start+183333);
    r=trial_finish(&m,start+183334);
    assert(r.duration_us==183334 && r.frames==3 && r.p50_us==50000);
    assert(r.p95_us==100000 && r.gap33==2 && r.gap50==1 && !r.gap100);
    reset();
    trial_present(&m,start);
    trial_reset(&m);
    r=trial_finish(&m,end);
    assert(!r.duration_us && !r.frames && !r.worst_us);
    reset();
    r=trial_finish(&m,start-1);
    assert(!r.duration_us && !r.frames);
    reset();
    for (int i=0;i<12000;++i) trial_present(&m,start+i*1000);
    r=trial_finish(&m,end);
    assert(r.lost && !r.p99_us && r.frames==12000);
    reset();
    trial_present(&m,start+2);
    trial_present(&m,start+1);
    r=trial_finish(&m,end);
    assert(r.lost);
    puts("Fixed minute, 60 / 59.94 / 30 cadence, stalls, partial runs, restart and capacity passed");
}
