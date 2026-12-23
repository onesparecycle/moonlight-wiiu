// SPDX-License-Identifier: GPL-3.0-or-later
#include "mock.h"
#include "audio_ax.c"
#include "audio.c"

static int start(int ch,int rate,int error) {
    fail=error;
    decoded=level=trims=reason=underruns=silent=resyncs=0;
    ax_used=limit=-1;cap_events=0;
    OPUS_MULTISTREAM_CONFIGURATION config={.sampleRate=rate,.channelCount=ch,.samplesPerFrame=5760};
    return audio_callbacks_wiiu.init(0,&config,NULL,0);
}
static void submit(int n) {audio_callbacks_wiiu.decodeAndPlaySample(NULL,n);}
static void stop(void) {
    for(int i=0;i<2;++i) audio_callbacks_wiiu.cleanup();
    assert(!sdl_started && !callback && !acquired && !opus);
    assert(cap_events==(ax_used!=-1)); // A/B viewer requires unique settings.
}
static void check_init(void) {
    assert(!start(2,48000,0) && ax_used==0 && !reason && !ax_started && sdl_started);
    submit(240);
    assert(level==5);
    stop();
    wiiu_audio_ax=1;
    for(int i=1;i<=8;++i) {
        assert(!start(i==1 ? 6 : 2,48000,i));
        assert(ax_used==0 && reason==(i==8 ? 4 : i==7 ? 3 : i==6 ? 2 : i));
        assert(!ax_started && sdl_started);
        stop();
    }
    assert(!start(2,24000,0) && reason==1 && ax_used==0);
    stop();
    assert(!start(2,48000,10) && reason==2 && ax_used==0);
    stop();
    assert(start(6,48000,11)<0);
    stop();
    assert(start(2,48000,12)<0);
    stop();
    int q=quit_calls;
    ax_started=true; // Borrow an already running renderer.
    assert(!start(2,48000,0) && ax_used==1);
    stop();
    assert(ax_started && q==quit_calls);
    ax_started=false;
}
static void tick(int first,int count,int volume) {
    int before=events;
    callback();
    assert(events==before);
    for(int c=0;c<2;++c) {
        AXVoice *v=&voices[c];
        assert(v->state && v->mask==3);
        AXVoiceOffsets *o=&v->offsets;
        for(int i=0;i<144;++i) {
            short expected=i<count ? (short)((int16_t)((c ? -1 : 1)*(first+i))*volume/100) : 0;
            assert(((const short *)o->data)[o->currentOffset+i]==expected);
        }
        o->currentOffset=(o->currentOffset+144)%(o->endOffset+1);
    }
}
static void cadence(void) {
    assert(!start(2,48000,0) && ax_used==1 && !reason && !sdl_started);
    gain=50;
    submit(240);
    assert(level==5);
    callback();
    assert(!voices[0].state && !voices[1].state);
    submit(240);
    assert(level==10);
    for(int i=0;i<3;i++) tick(1+144*i,144,50);
    tick(433,48,50);
    for(int i=0;i<12;i++) tick(0,0,50);
    gain=100;
    submit(240);
    tick(0,0,100); // Hold until two full periods can play.
    submit(240);
    tick(0,0,100); // One period of prepared silence.
    tick(481,144,100);
    tick(625,144,100);
    stop();
    assert(limit==40 && underruns==1 && silent==96+14*144 && !resyncs && cache_writes);
    assert(!start(2,48000,0));
    // Both ring cursors wrap in the middle of a packet.
    atomic_store(&ax.read,UINT32_MAX-160u);
    atomic_store(&ax.write,UINT32_MAX-160u);
    submit(480);
    for(int i=0;i<10000;i++) {
        if(i%5==0 || i%5==2 || i%5==4) submit(240);
        tick(1+i*144,144,100);
    }
    assert(!trims);
    // Duplicate callback cannot consume twice.
    callback();
    callback();
    tick(1+10000*144,144,100);
    voices[1].offsets.currentOffset+=1;
    callback();
    assert(!voices[0].state && !voices[1].state);
    stop();
    assert(!underruns && !silent && resyncs==1);
}
static void buffering(void) {
    media_config.audio_queue_ms=10;
    assert(!start(2,48000,0));
    submit(240);submit(240);submit(240);
    assert(trims==1 && level==10);
    tick(1,144,100);
    tick(145,144,100);
    stop();
    // Steam supplies a maximum decode capacity, independent of packet duration.
    assert(!start(2,48000,0));
    submit(5760);
    assert(level==120 && !trims);
    tick(1,144,100);
    stop();
    assert(limit>=120);
    media_config.audio_queue_ms=0;
    assert(!start(2,48000,0));
    for(int i=0;i<6;i++) submit(5760);
    assert(level==600 && trims==1);
    stop();
}
static void *blocked_frame(void *unused) {callback();return NULL;}
static void real_time(void) {
    // At 5, 10 and 20 ms per Opus packet the mixer must run cleanly
    // irrespective of the initial phase between the two independent clocks.
    for (int packet=240;packet<=960;packet*=2) {
        for (int phase=0;phase<144;phase+=24) {
            assert(!start(2,48000,0));
            int played=0,next=phase;
            for (int now=0;now<48000;now+=144) {
                if (now>=next) { submit(packet); next+=packet; }
                if (!played && decoded<2*packet) {
                    callback();
                    assert(!voices[0].state);
                } else {
                    tick(played+1,144,100);
                    played+=144;
                }
            }
            stop();
            assert(!underruns && !silent && !trims && !resyncs);
        }
    }
}
static void closing(void) {
    assert(!start(2,48000,0));
    submit(480);submit(480);
    atomic_store(&release,false);
    atomic_store(&hang,true);
    pthread_t t;
    assert(!pthread_create(&t,NULL,blocked_frame,NULL));
    while (!atomic_load(&inside)) sched_yield();
    stop();
    assert(!pthread_join(t,NULL));
    atomic_store(&hang,false);
    assert(!start(2,48000,0));
    submit(480);submit(480);tick(1,144,100);
    stop();
}
int main(void) {
    check_init();
    cadence();
    buffering();
    real_time();
    closing();
    puts("PASS native AX renderer mock: stereo TV+DRC, PCM wrap, gain, trim, starvation, fallback and teardown");
}
