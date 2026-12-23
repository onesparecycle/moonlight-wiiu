// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <coreinit/time.h>
#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

#define OS_THREAD_ATTRIB_AFFINITY_ANY 7
typedef struct { pthread_t id; int (*entry)(int, const char **); } OSThread;
static bool fail_create;
static unsigned joins;

static bool OSCreateThread(OSThread *t,int (*entry)(int,const char **),int argc,char *argv,
                           void *top,uint32_t size,int priority,unsigned attr)
{
    assert(!argc && !argv && !((uintptr_t)top%32));
    assert(size==65536 && priority>=24 && priority<=25 && attr==7);
    t->entry=entry;
    return !fail_create;
}
static void OSSetThreadName(OSThread *t,const char *name)
{
    assert(t->entry && !strcmp(name,"WarpULive"));
}
static void *launch(void *arg)
{
    OSThread *t=arg;
    assert(t->entry(0,NULL)==0);
    return NULL;
}
static void OSResumeThread(OSThread *t)
{
    assert(!pthread_create(&t->id,NULL,launch,t));
}
static void OSJoinThread(OSThread *t,int *status)
{
    assert(!status && !pthread_join(t->id,NULL));
    ++joins;
}
static void OSSleepTicks(OSTime ms)
{
    assert(ms==2 || ms==40);
    usleep(ms*1000);
}
