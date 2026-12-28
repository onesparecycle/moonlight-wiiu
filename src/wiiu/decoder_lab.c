// SPDX-License-Identifier: GPL-3.0-or-later
#include "decoder_lab.h"
#ifndef BENCH_HOST
#include "wiiu.h"
#include "metrics.h"
#include "../storage.h"
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

enum { GOP=60, WARM=60, SAMPLES=180 };
const DecoderCase bench_cases[] = {
#include "decoder_cases.inc"
};
#define NCASES (sizeof bench_cases / sizeof *bench_cases)
DecoderLab bench;
static FILE *logfile;
static unsigned char *clip;
static LENTRY units[GOP];
static bool opened;
static unsigned phase,depth,index_in_pack;
static const char *const modes[]={"decode","gx2","tv","mirror"};
static struct Sample { unsigned exec,prepare,total,bytes; } samples[SAMPLES];
static uint64_t wall_start;
static const DecoderCase *current(void) { return &bench_cases[index_in_pack]; }
static bool baseline(void) { return strstr(current()->name,"-c1s1r1")!=NULL; }

static bool load(void)
{
    const DecoderCase *c=current();
    char path[256];
    snprintf(path,sizeof path,WARPU_PATH "/decoder/%s.wdb",c->name);
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    clip=malloc(c->bytes);
    bool ok=clip && fread(clip,1,c->bytes,f)==c->bytes && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok) return false;
    uint32_t crc=~0u;
    for (unsigned i=0;i<c->bytes;i++) {
        crc^=clip[i];
        for (int j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    if (~crc!=c->crc) return false;
    unsigned pos=0;
    for (unsigned i=0;i<GOP;i++) {
        if (c->bytes-pos<4) return false;
        unsigned len=0;
        for (int j=0;j<4;j++) len=(len<<8)|clip[pos++];
        if (!len || len>512*1024 || len>c->bytes-pos) return false;
        units[i]=(LENTRY){.data=(char*)clip+pos,.length=(int)len};
        pos+=len;
    }
    return pos==c->bytes;
}

static void release_case(void)
{
    if (opened) decoder_callbacks_wiiu.cleanup();
    opened=false;
    free(clip);
    clip=NULL;
}

void bench_stop(void)
{
    release_case();
    if (logfile && fclose(logfile)) bench.error="SD write";
    logfile=NULL;
    bench.running=false;
}

static void fail(const char *error)
{
    bench.error=error;
    bench_stop();
}

static bool next_case(void)
{
    while (phase<4) {
        if (index_in_pack==NCASES) { phase++; index_in_pack=0; continue; }
        if (baseline() || (depth && !phase)) {
            bench.mode=modes[phase];
            bench.index=index_in_pack;
            bench.frames=0;
            return true;
        }
        index_in_pack++;
    }
    return false;
}

static void begin_pass(void)
{
    phase=index_in_pack=0;
    bench.running=true;
    bench.completed=bench.failed=bench.count=0;
    bench.fps_tenths=bench.p99_us=0;
    bench.pass++;
    while (next_case()) { bench.count++; index_in_pack++; }
    index_in_pack=phase=0;
    next_case();
    char path[256];
    struct stat st;
    for (unsigned i=1;i<=999;i++) {
        snprintf(bench.filename,sizeof bench.filename,"decoder-%03u.csv",i);
        snprintf(path,sizeof path,WARPU_PATH "/%s",bench.filename);
        if (stat(path,&st)==0) continue;
        if (errno!=ENOENT) break;
        logfile=fopen(path,"w");
        if (logfile) bench.files[bench.pass-1]=i;
        break;
    }
    if (!logfile) { fail("SD open"); return; }
    fprintf(logfile,"clip,mode,tv_height,run,frame,bytes,execute_us,prepare_us,total_us,wall_us,status\n");
    if (fflush(logfile) || ferror(logfile)) fail("SD write");
}

void bench_start(unsigned extended)
{
    bench_stop();
    depth=extended;
    bench=(DecoderLab){.passes=extended==BENCH_REPEAT ? 3u : 1u};
    begin_pass();
}

static int cmp(const void *a,const void *b)
{
    unsigned x=*(const unsigned*)a, y=*(const unsigned*)b;
    return (x>y)-(x<y);
}

static void finish(const char *status)
{
    uint64_t wall=bench.frames>WARM ? metrics_us()-wall_start : 0;
    unsigned n=bench.frames>WARM ? bench.frames-WARM : 0;
    release_case();
    const DecoderCase *c=current();
    if (status) {
        bench.failed++;
        fprintf(logfile,"%s,%s,%u,0,%u,0,0,0,0,0,%s\n",c->name,bench.mode,
                bench_tv_height(),bench.frames,status);
    } else {
        unsigned sorted[SAMPLES];
        uint64_t total=0;
        for (unsigned i=0;i<n;i++) {
            struct Sample v=samples[i];
            sorted[i]=v.total;
            total+=v.total;
            fprintf(logfile,"%s,%s,%u,%u,%u,%u,%u,%u,%u,%llu,ok\n",c->name,bench.mode,
                    bench_tv_height(),1+i/GOP,i%GOP,v.bytes,v.exec,v.prepare,v.total,
                    (unsigned long long)wall);
        }
        qsort(sorted,n,sizeof *sorted,cmp);
        bench.fps_tenths=total ? (10000000ULL*n)/total : 0;
        bench.p99_us=sorted[(99*n+99)/100-1];
        bench.completed++;
    }
    if (fflush(logfile) || ferror(logfile)) { fail("SD write"); return; }
    index_in_pack++;
    if (!next_case()) {
        bench_stop();
        // Only a completed pass may advance. User cancellation, HOME,
        // checksum errors and failed SD flushes all stop the entire series.
        if (!bench.error && bench.pass<bench.passes) {
            bench.prior_failed+=bench.failed;
            begin_pass();
        }
    }
}

void bench_tick(void)
{
    if (!bench.running) return;
    if (!opened) {
        if (!load()) { fail("SD clip / CRC"); return; }
        const DecoderCase *c=current();
        if (decoder_callbacks_wiiu.setup(VIDEO_FORMAT_H264,c->width,c->height,c->fps,NULL,0)) {
            finish("setup"); return;
        }
        opened=true;
        return;
    }
    // Return to the app loop frequently for HOME, B and system callbacks.
    for (int k=0;k<(phase ? 1 : 6);k++) {
        unsigned i=bench.frames;
        LENTRY *unit=&units[i%GOP];
        void *tex=NULL;
        unsigned exec=0;
        uint64_t begin=metrics_us();
        if (i==WARM) wall_start=begin;
        int rc=bench_submit(unit->data,unit->length,i+1,&exec,&tex);
        unsigned prepare=metrics_us()-begin;
        if (rc!=DR_OK || (!tex && i)) { finish(rc!=DR_OK ? "decode" : "missing"); return; }
        if (tex) {
            if (phase) bench_draw(tex,phase);
            wiiu_release_texture(tex);
        }
        unsigned elapsed=metrics_us()-begin;
        if (i>=WARM) samples[i-WARM]=(struct Sample){exec,prepare,elapsed,unit->length};
        if (++bench.frames==WARM+SAMPLES) { finish(NULL); return; }
    }
}
