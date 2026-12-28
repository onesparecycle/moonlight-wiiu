// SPDX-License-Identifier: GPL-3.0-or-later
#define BENCH_HOST
#define WARPU_PATH "."
#define VIDEO_FORMAT_H264 1
#define DR_OK 0
#include <assert.h>
#include <stddef.h>
#include "decoder_lab.h"
typedef struct { char *data; int length; } LENTRY;
static int opened_count,frames,error_at,drawn[4],released,wrong_id_at;
static uint64_t now;
static uint64_t metrics_us(void) { return now; }
unsigned bench_tv_height(void) { return 1080; }
static int setup(int fmt,int w,int h,int fps,void *ptr,int flags) {
    assert(!opened_count++ && fmt==1 && w<=1920 && h<=1080);
    return 0;
}
static void cleanup(void) { assert(--opened_count==0); }
static struct { int (*setup)(int,int,int,int,void*,int); void (*cleanup)(void); }
decoder_callbacks_wiiu={setup,cleanup};
void bench_draw(void *tex,unsigned mode) { assert(tex && mode>=1 && mode<=3); now+=8000; drawn[mode]++; }
static void wiiu_release_texture(void *tex) { assert(tex); released++; }
int bench_submit(char *data,int len,int n,unsigned *exec,void **out,unsigned *output_id) {
    assert(opened_count && len>=5 && data[4]==9);
    now+=10000+(bench.passes==3 ? bench.pass : 0);
    *exec=9000;
    *output_id=n-(bench.passes==3);
    *out=n==error_at || !*output_id ? NULL : data;
    if (n==wrong_id_at) (*output_id)--;
    frames++;
    return n==error_at ? -1 : 0;
}
#include "decoder_lab.c"
int main(void) {
    bench_start(1);
    assert(bench.running && bench.count==52);
    while(bench.running) bench_tick();
    assert(!bench.error && bench.completed==52 && !bench.failed);
    assert(!bench.lag_frames && bench.output_p99_us==10000 && bench.p99_us==18000);
    assert(frames==52*240 && released==frames && !opened_count);
    for(int i=1;i<=3;i++) assert(drawn[i]==2640);
    bench_start(0);
    assert(bench.count==44);
    bench_tick(); bench_tick(); bench_stop();
    assert(!opened_count && !bench.running);
    error_at=11;
    bench_start(0);
    while(bench.running) bench_tick();
    assert(bench.failed==44 && !opened_count);
    error_at=0;
    // A pre-existing report must survive a gap in the sequence.
    FILE *old=fopen("decoder-005.csv","w");
    assert(old && fputs("keep",old)>=0 && !fclose(old));
    bench_start(BENCH_REPEAT);
    while(bench.running) bench_tick();
    assert(!bench.error && !opened_count && bench.pass==3 && !bench.prior_failed);
    assert(bench.lag_frames==1 && bench.output_p99_us==28006 && bench.p99_us==18003);
    assert(bench.files[0]==4 && bench.files[1]==6 && bench.files[2]==7);
    bench_start(BENCH_REPEAT);
    while(bench.running && bench.pass==1) bench_tick();
    assert(bench.running && bench.pass==2);
    bench_stop(); bench_tick();
    assert(!bench.running && !opened_count && !bench.files[2]);
    assert(!rename("decoder","removed"));
    bench_start(BENCH_REPEAT); bench_tick();
    assert(bench.pass==1 && bench.error && !bench.running && !opened_count);
    assert(!rename("removed","decoder"));
    wrong_id_at=122;
    bench_start(BENCH_STANDARD);
    int start=released;
    while(bench.running) bench_tick();
    assert(!bench.error && bench.failed==44 && !opened_count && released==start+44*122);
    assert(!rename("decoder","removed"));
}
