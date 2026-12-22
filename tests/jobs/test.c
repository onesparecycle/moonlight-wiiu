#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>
#include <stdint.h>
#include "jobs.h"
static int joins, polls, interrupts, fail, mode;
static pthread_t owner;
static struct fake { pthread_t t; int (*fn)(void*); void *p; } fake;
static void *launch(void *unused) { fake.fn(fake.p); return NULL; }
static struct fake *create(int (*fn)(void*), void *p) {
  if (fail) return NULL;
  fake.fn=fn; fake.p=p;
  assert(!pthread_create(&fake.t,NULL,launch,NULL));
  return &fake;
}
static void join(struct fake *f) { assert(!pthread_join(f->t,NULL)); joins++; }
#define SDL_Thread struct fake
#define SDL_CreateThreadWithStackSize(fn,name,size,p) create(fn,p)
#define SDL_WaitThread(f,p) join(f)
#define SDL_Delay(ms) usleep((ms)*1000)
#define VPAD_BUTTON_B 2
static void LiInterruptConnection(void) { interrupts++; }
static int wiiu_proc_running(void) { assert(pthread_equal(owner,pthread_self())); ++polls; return mode!=2; }
static uint32_t wiiu_input_buttons_triggered(void) { return mode==1 && polls>=2 ? VPAD_BUTTON_B : 0; }
#define TEST_JOBS
#include "jobs.c"
static int work(void *p) {
  assert(!pthread_equal(owner,pthread_self()));
  if(mode) while(!job_cancelled()) usleep(1000);
  return *(int*)p;
}
int main(void) {
  int result=19;
  owner=pthread_self();
  assert(job_run(work,&result,false)==19 && !job_cancelled() && joins==1);
  mode=1;polls=0;
  assert(job_run(work,&result,true)==19 && job_cancelled() && joins==2 && interrupts);
  assert(job_run(work,&result,false)<0 && joins==2);
  job_reset(); mode=0;fail=1;
  assert(job_run(work,&result,false)<0 && joins==2);
  fail=0;mode=2;
  assert(job_run(work,&result,false)==19 && job_exiting() && joins==3);
}
