// SPDX-License-Identifier: GPL-3.0-or-later
#define BENCH_HOST
#define WARPU_PATH "."
#define VIDEO_FORMAT_H264 1
#define DR_OK 0
#include <assert.h>
#include "decoder_lab.h"
typedef struct { char *data; int length; } LENTRY;
static int opened_count,frames,error_at,drawn[4],released;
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
int bench_submit(char *data,int len,int n,unsigned *exec,void **out) {
    assert(opened_count && len>=5 && data[4]==9);
    now+=10000;
    *exec=9000;
    *out=data;
    frames++;
    return n==error_at ? -1 : 0;
}
#include "decoder_lab.c"
int main(void) {
    bench_start(1);
    assert(bench.running && bench.count==28);
    while(bench.running) bench_tick();
    assert(!bench.error && bench.completed==28 && !bench.failed);
    assert(frames==28*240 && released==frames && !opened_count);
    for(int i=1;i<=3;i++) assert(drawn[i]==1200);
    bench_start(0);
    assert(bench.count==20);
    bench_tick(); bench_tick(); bench_stop();
    assert(!opened_count && !bench.running);
    error_at=11;
    bench_start(0);
    while(bench.running) bench_tick();
    assert(bench.failed==20 && !opened_count);
    assert(!rename("decoder","removed"));
    bench_start(0); bench_tick();
    assert(bench.error && !bench.running && !opened_count);
}
