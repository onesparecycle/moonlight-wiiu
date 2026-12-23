// SPDX-License-Identifier: GPL-3.0-or-later
// Native stereo for the Wii U. A single decoder feeds a single AX callback.
// The callback only touches static storage, the current voices and the data
// cache. No allocation, logging, Opus, waiting or lock acquisition here.
#include "audio_ax.h"
#include "metrics.h"
#include <coreinit/cache.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <sndcore2/core.h>
#include <sndcore2/voice.h>
#include <limits.h>
#include <stdatomic.h>
#include <string.h>

enum {
    RATE = 48000, PERIOD = 144, SLOTS = 4, PRIME = PERIOD * 2,
    CAPACITY = 32768, MASK = CAPACITY - 1
};
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "AX needs lock-free counters");
_Static_assert(!(CAPACITY & MASK), "Use a power of two for unsigned counter wrap");
_Static_assert(!(PERIOD * sizeof(int16_t) % 32), "Flush whole Wii U cache lines");

// One producer publishes complete packets after both channels are written.
// The consumer releases frames only after copying them to AX-owned planes.
static struct {
    _Alignas(32) atomic_uint write;
    unsigned limit;
    atomic_uint prefill;
    _Alignas(32) atomic_uint read;
    unsigned underruns, silent, resyncs;
    bool running, buffering;
    unsigned last_slot;
    _Alignas(32) int16_t pcm[CAPACITY][2];
    _Alignas(32) int16_t plane[2][SLOTS * PERIOD];
    AXVoice *voice[2];
    bool owner, registered;
} ax;
static atomic_uint active, callbacks;

static void fill_slot(unsigned slot)
{
    unsigned read=atomic_load_explicit(&ax.read,memory_order_relaxed);
    unsigned available=atomic_load_explicit(&ax.write,memory_order_acquire)-read;
    if (ax.buffering && available>=atomic_load(&ax.prefill)) ax.buffering=false;
    unsigned n=ax.buffering ? 0 : available<PERIOD ? available : PERIOD;
    if (n<PERIOD) {
        if (!ax.buffering && ax.underruns<INT_MAX) ++ax.underruns;
        ax.buffering=true;
        unsigned pad=PERIOD-n;
        ax.silent=ax.silent>INT_MAX-pad ? INT_MAX : ax.silent+pad;
    }
    for (unsigned c=0;c<2;++c) {
        int16_t *out=ax.plane[c]+slot*PERIOD;
        for (unsigned i=0;i<n;++i) out[i]=ax.pcm[(read+i)&MASK][c];
        if (n<PERIOD) memset(out+n,0,(PERIOD-n)*sizeof *out);
        DCStoreRange(out,PERIOD*sizeof *out);
    }
    atomic_store_explicit(&ax.read,read+n,memory_order_release);
}

static void mix_frame(void)
{
    if (!ax.running) {
        unsigned read=atomic_load_explicit(&ax.read,memory_order_relaxed);
        unsigned available=atomic_load_explicit(&ax.write,memory_order_acquire)-read;
        if (available<atomic_load(&ax.prefill)) return;
        fill_slot(0);
        fill_slot(1);
        // Both channels start inside the same mixer tick.
        for (unsigned c=0;c<2;++c) AXSetVoiceState(ax.voice[c],AX_VOICE_STATE_PLAYING);
        ax.last_slot=0;
        ax.running=true;
        return;
    }
    AXVoiceOffsets pos[2];
    for (unsigned c=0;c<2;++c) AXGetVoiceOffsets(ax.voice[c],&pos[c]);
    unsigned current=pos[0].currentOffset;
    unsigned slot=current/PERIOD;
    if (current!=pos[1].currentOffset || current%PERIOD || slot>=SLOTS ||
        (slot!=ax.last_slot && slot!=(ax.last_slot+1)%SLOTS)) {
        // A discontinuity must never cause us to overwrite an active plane,
        // play an old loop or leave the channels permanently out of phase.
        for (unsigned c=0;c<2;++c) {
            AXSetVoiceState(ax.voice[c],AX_VOICE_STATE_STOPPED);
            AXSetVoiceCurrentOffset(ax.voice[c],0);
        }
        ax.running=false;
        if (ax.resyncs<INT_MAX) ++ax.resyncs;
        return;
    }
    if (slot==ax.last_slot) return; // Mixer has not consumed the previous period.
    ax.last_slot=slot;
    fill_slot((slot+1)%SLOTS);
}

static void frame_callback(void)
{
    atomic_fetch_add(&callbacks,1);
    if (atomic_load(&active)) mix_frame();
    atomic_fetch_sub(&callbacks,1);
}

void audio_ax_close(void)
{
    if (ax.registered) {
        atomic_store(&active,0);
        AXDeregisterAppFrameCallback(frame_callback);
        while (atomic_load(&callbacks)) OSSleepTicks(OSMillisecondsToTicks(1));
        ax.registered=false;
        // Comparison requires a single final value, even when a longer
        // packet increased the effective cap during playback.
        metrics_event("audio_limit_ms",ax.limit/(RATE/1000));
        metrics_event("audio_ax_underruns",(int)ax.underruns);
        metrics_event("audio_ax_silent_frames",(int)ax.silent);
        metrics_event("audio_ax_resyncs",(int)ax.resyncs);
    }
    for (unsigned c=0;c<2;++c) if (ax.voice[c]) {
        AXSetVoiceState(ax.voice[c],AX_VOICE_STATE_STOPPED);
        AXFreeVoice(ax.voice[c]);
        ax.voice[c]=NULL;
    }
    if (ax.owner) AXQuit();
    ax.owner=false;
}

static enum AxAudioStatus setup(void)
{
    if (!AXIsInit()) {
        AXInitParams init={.renderer=AX_INIT_RENDERER_48KHZ, .pipeline=AX_INIT_PIPELINE_SINGLE};
        AXInitWithParams(&init);
        if (!AXIsInit()) return AX_AUDIO_RENDERER;
        ax.owner=true;
    }
    if (AXGetInputSamplesPerSec()!=RATE || AXGetInputSamplesPerFrame()!=PERIOD)
        return AX_AUDIO_RENDERER;
    memset(ax.plane,0,sizeof ax.plane);
    DCStoreRange(ax.plane,sizeof ax.plane);
    for (unsigned c=0;c<2;++c) {
        AXVoice *v=ax.voice[c]=AXAcquireVoice(31,NULL,NULL);
        if (!v) return AX_AUDIO_VOICES;
        AXVoiceOffsets offset={.dataType=AX_VOICE_FORMAT_LPCM16,
            .loopingEnabled=AX_VOICE_LOOP_ENABLED,.endOffset=SLOTS*PERIOD-1,.data=ax.plane[c]};
        AXVoiceVeData level={.volume=0x8000};
        AXVoiceDeviceMixData mix[6]={0};
        mix[c].bus[0].volume=0x8000;
        AXSetVoiceState(v,AX_VOICE_STATE_STOPPED);
        AXSetVoiceOffsets(v,&offset);
        AXSetVoiceVe(v,&level);
        AXSetVoiceSrcType(v,AX_VOICE_SRC_TYPE_NONE);
        if (AXSetVoiceSrcRatio(v,1.0f)!=AX_VOICE_RATIO_RESULT_SUCCESS ||
            AXSetVoiceDeviceMix(v,AX_DEVICE_TYPE_TV,0,mix)!=AX_RESULT_SUCCESS ||
            AXSetVoiceDeviceMix(v,AX_DEVICE_TYPE_DRC,0,mix)!=AX_RESULT_SUCCESS)
            return AX_AUDIO_ROUTING;
    }
    if (AXRegisterAppFrameCallback(frame_callback)!=AX_RESULT_SUCCESS) return AX_AUDIO_CALLBACK;
    ax.registered=true;
    return AX_AUDIO_OK;
}

enum AxAudioStatus audio_ax_open(unsigned rate,unsigned channels,unsigned queue_ms)
{
    if (rate!=RATE || channels!=2) return AX_AUDIO_FORMAT;
    atomic_store(&ax.read,0);
    atomic_store(&ax.write,0);
    atomic_store(&ax.prefill,PRIME);
    ax.running=ax.buffering=false;
    ax.silent=ax.underruns=ax.resyncs=0;
    ax.limit=queue_ms && queue_ms<=500 ? queue_ms*(RATE/1000) : CAPACITY;
    if (ax.limit<PRIME) ax.limit=PRIME;
    enum AxAudioStatus status=setup();
    if (status!=AX_AUDIO_OK) {
        audio_ax_close();
        return status;
    }
    metrics_event("audio_period_samples",PERIOD);
    metrics_event("audio_rate_hz",RATE);
    metrics_event("audio_ax_initial_ms",ax.limit/(RATE/1000));
    atomic_store(&active,1);
    return status;
}

void audio_ax_submit(const int16_t *pcm,unsigned frames,unsigned gain)
{
    unsigned write=atomic_load_explicit(&ax.write,memory_order_relaxed);
    unsigned queued=write-atomic_load_explicit(&ax.read,memory_order_acquire);
    // A single packet can run out before the next arrives because one AX
    // period is queued ahead. Wait for one packet plus that guard, bounded
    // at 20 ms + one period for unusually long Steam packets.
    unsigned prefill=(frames>RATE/50 ? RATE/50 : frames)+PERIOD;
    if (prefill>atomic_load_explicit(&ax.prefill,memory_order_relaxed))
        atomic_store(&ax.prefill,prefill);
    // Steam gives us a decoder capacity of 120 ms. Use the actual Opus packet
    // duration to keep room for two packets without inflating the initial cap.
    if (frames<=CAPACITY/2 && frames*2>ax.limit) {
        ax.limit=frames*2;
    }
    bool trim=frames>ax.limit-queued;
    if (!trim) {
        for (unsigned i=0;i<frames;++i) {
            int16_t *out=ax.pcm[(write+i)&MASK];
            for (unsigned c=0;c<2;++c) {
                int sample=pcm[2*i+c];
                out[c]=(int16_t)(gain==100 ? sample : sample*(int)gain/100);
            }
        }
        atomic_store_explicit(&ax.write,write+frames,memory_order_release);
        queued+=frames;
    }
    metrics_audio(queued/(RATE/1000),trim);
}
