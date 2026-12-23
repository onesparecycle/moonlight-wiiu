#pragma once
#include <assert.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/time.h>
#include <stdatomic.h>
#include <unistd.h>
#include "metrics.h"

int LiGetPendingVideoFrames(void) { return 1; }
typedef pthread_mutex_t OSFastMutex;
typedef pthread_t OSThread;
typedef uint64_t OSTime;
typedef struct { int tm_year,tm_mon,tm_mday,tm_hour,tm_min,tm_sec,tm_msec; } OSCalendarTime;
#define OSFastMutex_Lock pthread_mutex_lock
#define OSFastMutex_Unlock pthread_mutex_unlock
#define OSFastMutex_Init(lock,name) pthread_mutex_init(lock,NULL)
#define OS_THREAD_ATTRIB_AFFINITY_ANY 0
#define OSSetThreadName(thread,name) (void)0
#define OSJoinThread(t,y) pthread_join(*(t),y)
static int (*proc)(int,const char **);
static void *thread_enter(void *arg) { proc(0, NULL); return NULL; }
#define OSCreateThread(t,p,...) ((proc = p) != NULL)
#define OSResumeThread(t) pthread_create(t,NULL,thread_enter,NULL)
#define OSSleepTicks usleep
#define OSTicksToMicroseconds(n) (n)
#define OSMillisecondsToTicks(n) ((n)*1000)
static atomic_uint_fast64_t fake_us;
static OSTime OSGetSystemTime(void) {
  uint64_t us=atomic_load(&fake_us);
  if (us) return us;
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000000ULL + ts.tv_nsec / 1000;
}
#define OSGetTime OSGetSystemTime
static void OSTicksToCalendarTime(OSTime now, OSCalendarTime *t) {
  static int count = 0;
  *t = (OSCalendarTime){2026,0,1,0,0,count++,0};
}
#define GX2_VERTEX_BUFFER_ALIGNMENT 64
#define GX2_SURFACE_DIM_TEXTURE_2D 0
#define GX2_SURFACE_USE_TEXTURE 0
#define GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8 0
#define GX2_TILE_MODE_LINEAR_ALIGNED 0
#define GX2R_RESOURCE_BIND_TEXTURE 0
#define GX2R_RESOURCE_USAGE_CPU_WRITE 0
#define GX2R_RESOURCE_USAGE_GPU_READ 0
#define GX2R_RESOURCE_BIND_NONE 0
#define GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER 0
#define GX2InitTextureRegs(...) (void)0
#define GX2_COMP_MAP(...) 0
#define GX2Invalidate(...) (void)0
typedef struct { unsigned width,height,pitch,depth,dim,use,format,tileMode,mipLevels; uint32_t *image; } GX2Surface;
typedef struct { GX2Surface surface; unsigned viewNumSlices,viewNumMips,compMap; } GX2Texture;
static int GX2RCreateSurface(GX2Surface *s, int flags) {
  s->pitch = s->width + 4;
  s->image = calloc(s->pitch * s->height, 4);
  return !!s->image;
}
#define GX2RLockSurfaceEx(s,level,flags) ((s)->image)
#define GX2RUnlockSurfaceEx(...) (void)0
#define GX2RDestroySurfaceEx(s,flags) free((s)->image)
void Font_DrawQuad(GX2Texture *t, const float *xy) {
  assert(t->surface.image[0] != 0 && xy[0] < xy[4]);
}
