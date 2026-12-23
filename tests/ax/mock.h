// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdatomic.h>
#include <stdint.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <stdbool.h>
typedef int GX2Texture;
#include "wiiu.h"

enum { AX_VOICE_STATE_STOPPED, AX_VOICE_STATE_PLAYING, AX_VOICE_LOOP_ENABLED=1, AX_VOICE_FORMAT_LPCM16=10,
       AX_DEVICE_TYPE_TV=0, AX_DEVICE_TYPE_DRC=1, AX_INIT_RENDERER_48KHZ=1, AX_INIT_PIPELINE_SINGLE=0,
       AX_VOICE_SRC_TYPE_NONE=0, AX_RESULT_SUCCESS=0, AX_VOICE_RATIO_RESULT_SUCCESS=0 };
typedef struct { uint32_t renderer, pad, pipeline; } AXInitParams;
typedef struct { uint16_t volume; int16_t delta; } AXVoiceVeData;
typedef struct { AXVoiceVeData bus[4]; } AXVoiceDeviceMixData;
typedef struct {
    uint16_t dataType, loopingEnabled;
    uint32_t loopOffset, endOffset, currentOffset;
    const void *data;
} AXVoiceOffsets;
typedef struct { AXVoiceOffsets offsets; int state; unsigned mask; bool allocated; } AXVoice;
static AXVoice voices[2];
static void (*callback)(void);
static bool ax_started, sdl_started;
static int fail, acquired, quit_calls;
static unsigned cache_writes;
static atomic_bool hang, inside, release;
static bool AXIsInit(void) { return ax_started; }
static void AXInitWithParams(AXInitParams *p) {
    assert(!sdl_started && !ax_started && p->renderer==1 && p->pipeline==0);
    ax_started=fail!=10;
}
static void AXQuit(void) {
    assert(ax_started && !callback && !acquired);
    ax_started=false;
    ++quit_calls;
}
static unsigned AXGetInputSamplesPerSec(void) {return fail==2 ? 32000 : 48000;}
static unsigned AXGetInputSamplesPerFrame(void) {return fail==6 ? 96 : 144;}
static AXVoice *AXAcquireVoice(unsigned int prio, void *cb, void *arg) {
    assert(ax_started && acquired<2 && prio==31);
    if ((fail==3 && acquired) || fail==7) return NULL;
    AXVoice *v=&voices[acquired++];
    *v=(AXVoice){.allocated=true};
    return v;
}
static void AXFreeVoice(AXVoice *v) {
    assert(v && v->allocated && !v->state && !callback);
    v->allocated=false;
    --acquired;
}
static void AXSetVoiceVe(AXVoice *v, AXVoiceVeData *d) {assert(d->volume==0x8000 && !d->delta);}
static int AXSetVoiceSrcRatio(AXVoice *v, float r) {assert(r==1);return fail==8 ? -1 : 0;}
static void AXSetVoiceSrcType(AXVoice *v, unsigned s) {assert(s==0);}
static int AXSetVoiceDeviceMix(AXVoice *v, unsigned dev, unsigned index, AXVoiceDeviceMixData *mix) {
    assert(dev<2 && !index);
    for (int c=0;c<(dev==0 ? 6 : 2);c++) for(int b=0;b<4;b++)
        assert(mix[c].bus[b].volume==((c==v-voices && !b) ? 0x8000 : 0));
    v->mask|=1u<<dev;
    return fail==4 && dev==1 ? -1 : 0;
}
static void AXSetVoiceOffsets(AXVoice *v, AXVoiceOffsets *o) {
    assert(o->dataType==10 && o->loopingEnabled==1 && o->loopOffset==0 && !o->currentOffset);
    assert(((uintptr_t)o->data%32)==0 && (o->endOffset+1)%144==0);
    v->offsets=*o;
}
static void AXGetVoiceOffsets(AXVoice *v, AXVoiceOffsets *o) {
    assert(v->allocated);
    *o=v->offsets;
}
static void AXSetVoiceCurrentOffset(AXVoice *v, unsigned off) { assert(off==0);v->offsets.currentOffset=off; }
static void AXSetVoiceState(AXVoice *v, unsigned s) {
    assert(v->allocated && (!s || v->mask==3));
    v->state=s;
}
static void DCStoreRange(void *data, unsigned size) {
    assert(data && size && !(size%32) && !((uintptr_t)data%32));
    ++cache_writes;
    if (atomic_load(&hang)) {
        atomic_store(&inside,true);
        while (!atomic_load(&release)) sched_yield();
    }
}
static int AXRegisterAppFrameCallback(void (*cb)(void)) {
    assert(ax_started && acquired==2 && !callback);
    if (fail==5) return -1;
    callback=cb;
    return 0;
}
static int AXDeregisterAppFrameCallback(void (*cb)(void)) {
    assert(callback==cb);
    callback=NULL;
    atomic_store(&release,true);
    return 0;
}
#define OSMillisecondsToTicks(t) ((t)*1000)
#define OSSleepTicks(t) usleep(t)
static int ax_used=-1, reason, underruns, silent, resyncs, trims, level, gain=100, limit, cap_events, events;
void metrics_audio(uint32_t ms, bool drop) {level=ms; trims+=drop;}
void metrics_event(const char *key,int n) {
    ++events;
    if (!strcmp(key,"audio_backend_ax")) ax_used=n;
    if (!strcmp(key,"audio_ax_fallback")) reason=n;
    if (!strcmp(key,"audio_ax_underruns")) underruns=n;
    if (!strcmp(key,"audio_ax_silent_frames")) silent=n;
    if (!strcmp(key,"audio_ax_resyncs")) resyncs=n;
    if (!strcmp(key,"audio_limit_ms")) {limit=n; ++cap_events;}
}
int quick_volume(void) {return gain;}
int wiiu_audio_ax;
wiiu_media_config_t media_config={.audio_samples=512,.audio_queue_ms=40};
typedef int SDL_AudioDeviceID;
typedef struct { int freq,format,channels,samples; } SDL_AudioSpec;
#define SDL_zero(obj) memset(&(obj),0,sizeof(obj))
#define SDL_AUDIO_ALLOW_SAMPLES_CHANGE 1
#define AUDIO_S16SYS 1
static SDL_AudioDeviceID SDL_OpenAudioDevice(void *device,int cap,SDL_AudioSpec *want,SDL_AudioSpec *have,int flags) {
    assert(!sdl_started && !callback && !acquired);
    if (fail==11) return 0;
    *have=*want;
    sdl_started=true;
    return 1;
}
static const char *SDL_GetError(void) {return "test only";}
static void SDL_PauseAudioDevice(int d,int paused) {assert(d==1 && !paused && sdl_started);}
static void SDL_CloseAudioDevice(int d) {assert(d==1 && sdl_started);sdl_started=false;}
static uint32_t SDL_GetQueuedAudioSize(int d) {assert(sdl_started);return 0;}
static int SDL_QueueAudio(int d, const void *s, uint32_t b) {assert(sdl_started);return 0;}
typedef int OpusMSDecoder;
static int opus, decoded;
static OpusMSDecoder *opus_multistream_decoder_create(int hz,int ch,int st,int coupl,const uint8_t *map,int *rc) {
    assert(!opus);
    *rc=fail==12 ? -1 : 0;
    if (*rc) return NULL;
    opus=1;
    return &opus;
}
static void opus_multistream_decoder_destroy(OpusMSDecoder *dec) {assert(opus);opus=0;}
static int opus_multistream_decode(OpusMSDecoder *dec,const unsigned char *data,int n,short *output,int capacity,int fec) {
    assert(opus && n<=capacity);
    for(int i=0;i<n;++i) {
        short x=(int16_t)(++decoded);
        output[2*i]=x;
        output[2*i+1]=(int16_t)(-x);
    }
    return n;
}
