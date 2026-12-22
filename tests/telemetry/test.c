// Host-only integration smoke test. Wii U thread and texture calls are mocked.
#include "mock.h"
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
  metrics_present(i, t, t);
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
  metrics_stop();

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
  return 0;
}
