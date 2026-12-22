#include "jobs.h"
#include <stdatomic.h>
#ifndef TEST_JOBS
#include "wiiu.h"
#include <SDL2/SDL.h>
#include <vpad/input.h>
#endif

static atomic_bool cancelled;
static bool exiting;

void job_reset(void) { if (!exiting) atomic_store(&cancelled, false); }
bool job_exiting(void) { return exiting; }
bool job_cancelled(void) { return atomic_load(&cancelled); }

struct operation {
  int (*fn)(void*);
  void *data;
  int result;
  atomic_bool done;
};

static int perform(void *opaque) {
  struct operation *op = opaque;
  op->result = op->fn(op->data);
  atomic_store(&op->done, true);
  return 0;
}

int job_run(int (*fn)(void*), void *data, bool interrupt_stream) {
  if (job_cancelled()) return -1;
  struct operation op = { .fn = fn, .data = data };
  atomic_init(&op.done, false);
  SDL_Thread *thread = SDL_CreateThreadWithStackSize(perform, "HostControl", 512 * 1024, &op);
  if (!thread) return -1;
  while (!atomic_load(&op.done)) {
    if (!exiting && !wiiu_proc_running()) exiting = true;
    if (exiting || (wiiu_input_buttons_triggered() & VPAD_BUTTON_B))
      atomic_store(&cancelled, true);
    if (job_cancelled() && interrupt_stream) LiInterruptConnection();
    SDL_Delay(4);
  }
  SDL_WaitThread(thread, NULL);
  return op.result;
}

bool job_begin_rollback(void) {
  if (exiting || !job_cancelled()) return false;
  job_reset();
  return true;
}

void job_end_rollback(void) {
  atomic_store(&cancelled, true);
}
