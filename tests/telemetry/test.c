// Host-only integration smoke test. Wii U thread and texture calls are mocked.
#include "mock.h"
#include "home_network.h"
#include "home_feedback.h"
#include "../../src/wiiu/metrics.c"
#include <assert.h>

static void *producer(void *arg)
{
  intptr_t id = (intptr_t)arg;
  for (int i = 0; i < 60000; i++) metrics_event("stress", id * 60000 + i);
  return NULL;
}

static void send_frame(int i)
{
  uint64_t t = metrics_us();
  DECODE_UNIT du = {.frameNumber=i, .fullLength=8100+i, .frameType=(i==1),
                    .enqueueTimeMs=4000, .receiveTimeMs=3998, .frameHostProcessingLatency=31};
  metrics_decode(&du, 4001, t, 0);
  metrics_input(i % 2);
  metrics_audio(12, i == 3);
  metrics_present(i, t, t,100+i,i==4);
}

int main(void)
{
  metrics_start(2, 2, 854, 480, 60, 3500, 1392);
  for (int i = 1; i <= 65; i++) {
    send_frame(i);
    usleep(16667);
  }
  metrics_draw(false);
  metrics_draw(true);
  metrics_event("disconnect", -1);
  for (int i=0;i<50 && !metrics_window().window;i++) usleep(10000);
  LiveWindow live=metrics_window();
  assert(live.window && live.fps>0 && live.queue_us==1000 && live.audio_ms==12);
  metrics_stop();

  assert(!metrics_window().window);
  metrics_start(0, 1, 854, 480, 60, 4000, 1392);
  pthread_t p[4];
  for (intptr_t i = 0; i < 4; i++) assert(!pthread_create(p+i, NULL, producer, (void*)i));
  for (int i = 0; i < 4; i++) pthread_join(p[i], NULL);
  metrics_stop();

  metrics_start(0, 2, 854, 480, 60, 6000, 1392);
  for (int i = 1; i <= 400; i++) send_frame(i);
  metrics_stop();

  metrics_start(1, 0, 854, 480, 60, 4000, 1392);
  metrics_draw(true);
  metrics_stop();
  metrics_stop();
  metrics_end_playback();
  assert(metrics_last_trial() && !metrics_last_trial()->frames);
  metrics_start(0,0,854,480,60,3500,1392);
  assert(metrics_trial_progress()==TRIAL_OFF && !metrics_last_trial());
  // A virtual 60 Hz session. Reset after an initial presentation, then
  // suppress the final second. Stopping must count all 60 seconds.
  const uint64_t clock=5000000000ULL;
  atomic_store(&fake_us,clock);
  metrics_start(1,0,854,480,60,3500,1392);
  HomeNetwork transport={0};
  uint32_t lastPlayback=0, lastTransport=0;
  for (uint32_t i=1;i<=3;i++) {
    home_network_block(&transport,100,60,false);
    atomic_store(&fake_us,clock+i*1000000);
    for (int j=0;j<100 && metrics_window().window<i;j++) usleep(10000);
    LiveWindow stalled=metrics_window();
    assert(stalled.window==i && !stalled.submitted);
    unsigned char report[56];
    assert(!home_feedback_pack(stalled,1,&lastPlayback,report));
    assert(!home_network_take(&transport,1,i-1,&lastTransport,report));
    assert(home_network_take(&transport,1,stalled.window,&lastTransport,report));
    assert(report[8]==i && report[12]==100 && report[20]==40);
  }
  DECODE_UNIT recovery={.frameNumber=10,.fullLength=100};
  for (int status=1;status<=4;status++) metrics_decode(&recovery,0,metrics_us(),status);
  atomic_store(&fake_us,clock+4000000);
  for (int j=0;j<100 && metrics_window().window<4;j++) usleep(10000);
  assert(metrics_window().submitted==4 && metrics_window().errors==3);
  metrics_stop();
  atomic_store(&fake_us,clock);
  metrics_start(2,1,854,480,60,3500,1392);
  assert(metrics_trial_progress()==TRIAL_WAITING);
  metrics_present(0,0,0,0,0);
  atomic_store(&fake_us,clock+20000000);
  metrics_restart_trial();
  metrics_present(1,20000000,20000000,0,0);
  for (int i=0;i<3540;++i) {
    uint64_t t=35000000+(uint64_t)i*1000000/60;
    atomic_store(&fake_us,clock+t);
    metrics_present(i+2,t,t,i<600 ? 4000 : 8000,i==1);
    if (i%60==0) metrics_audio(i<600 ? 5 : 20,false);
    if (i%900==899)
      while (atomic_load(&session.read)!=atomic_load(&session.write)) usleep(1000);
  }
  metrics_audio(90,true);
  metrics_drop(3);
  atomic_store(&fake_us,clock+95000000);
  metrics_drop(54); // exactly at the exclusive right boundary
  metrics_stop();
  const TrialResult *r=metrics_last_trial();
  assert(r && r->frames==3540 && r->duration_us==60000000 && r->p99_us==16667);
  assert(r->worst_us==1016667 && r->trims==1 && r->drops==3 && !r->lost);
  assert(r->logged && !r->sd_error && !r->limited && !r->bins[59]);
  assert(r->audio_blocks==60 && r->video_draws==3542 && r->have_display_queue && r->have_audio_queue);
  assert(r->mean_display_us>4000 && r->mean_display_us<8000 && r->mean_audio_us>5000);
  assert(metrics_trial_progress()==TRIAL_OFF);

  // A slow teardown must never turn a short trial into a complete minute.
  // Earlier samples still in the ring count; later diagnostics still reach SD.
  const uint64_t base=clock+100000000;
  atomic_store(&fake_us,base);
  metrics_start(0,1,854,480,60,3500,1392);
  metrics_present(0,0,0,0,0);
  atomic_store(&fake_us,base+15000000);
  metrics_present(1,15000000,15000000,0,0);
  metrics_drop(2);
  metrics_audio(80,true);
  atomic_store(&fake_us,base+74490000);
  metrics_present(2,74490000,74490000,0,0);
  atomic_store(&fake_us,base+74500000);
  metrics_end_playback();
  metrics_drop(4); // exactly at cutoff
  atomic_store(&fake_us,base+74700000);
  metrics_audio(70,true);
  metrics_drop(8);
  DECODE_UNIT du={.frameNumber=3};
  metrics_decode(&du,0,74700000,2);
  metrics_restart_trial(); // a late input callback must not erase the trial
  atomic_store(&fake_us,base+76000000);
  metrics_end_playback();
  metrics_event("dsu_reports",42);
  metrics_stop();
  r=metrics_last_trial();
  assert(r && r->logged && !r->lost && r->duration_us==59500000);
  assert(r->frames==2 && r->p50_us==59490000 && r->worst_us==59490000);
  assert(r->trims==1 && r->drops==2 && !r->errors);
  return 0;
}
