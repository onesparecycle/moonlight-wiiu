// SPDX-License-Identifier: GPL-3.0-or-later
#include "live_worker.h"
#include "live.h"
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <stdatomic.h>
#include <string.h>

enum { READY=4, INDEX=3, JSON_SIZE=650, COMMAND_SIZE=8, FRESH_MS=150, ACK_MS=250 };
enum { EMPTY, POSTED, CLAIMED, ACCEPTED, REFUSED, ABANDONED };
typedef struct {
    OSTime published;
    uint32_t ms;
    bool pressure;
    char json[JSON_SIZE+1];
} Snapshot;

// Single producer and consumer. Each owns one slot, with the third held
// by the atomic exchange point. A faster publisher overwrites only the
// unconsumed slot. The consumer never holds up a GamePad poll.
static Snapshot slots[3];
static atomic_uint middle, command_state, stopping;
static struct {
    OSTime posted;
    char name[COMMAND_SIZE+1];
} command;
static OSThread thread;
static uint8_t stack[64*1024] __attribute__((aligned(32)));
static uint32_t opened;
static unsigned back, generation; // Main thread only
static bool started;              // Main thread only
static bool dispatched;           // Worker only

static bool late(OSTime start, unsigned limit)
{
    return OSGetSystemTime()-start >= (OSTime)OSMillisecondsToTicks(limit);
}

static bool queue_action(const char *name)
{
    dispatched=true;
    if (atomic_load(&stopping) || atomic_load(&command_state)!=EMPTY || !name) return false;
    size_t n=strnlen(name,sizeof command.name);
    if (!n || n>=sizeof command.name) return false;
    memcpy(command.name,name,n+1);
    command.posted=OSGetSystemTime();
    atomic_store(&command_state,POSTED);
    while (!atomic_load(&stopping)) {
        unsigned phase=atomic_load(&command_state);
        if (phase==ACCEPTED || phase==REFUSED) {
            atomic_store(&command_state,EMPTY);
            return phase==ACCEPTED;
        }
        if (late(command.posted,ACK_MS)) {
            // Withdraw an unclaimed request. If already claimed, reserve its
            // storage until the main thread returns and retires the late ack.
            if (phase==POSTED || phase==CLAIMED) {
                unsigned next=phase==POSTED ? EMPTY : ABANDONED;
                if (atomic_compare_exchange_strong(&command_state,&phase,next)) return false;
            }
            continue;
        }
        OSSleepTicks(OSMillisecondsToTicks(2));
    }
    return false;
}

static bool fresh(const Snapshot *s,uint32_t *now_ms)
{
    // Keep the payload timestamp intact, but charge the transport lease and
    // push rate limit for elapsed worker time, including time inside tick.
    // Only the owner may close the socket. Never forward an expired time.
    if (atomic_load(&stopping) || !s->json[0]) return false;
    OSTime age=OSGetSystemTime()-s->published;
    if (age<0 || age>=(OSTime)OSMillisecondsToTicks(FRESH_MS)) return false;
    uint32_t elapsed=(uint32_t)OSTicksToMilliseconds(age);
    if (s->ms-opened>=LIVE_SESSION_MS-elapsed) return false;
    *now_ms=s->ms+elapsed;
    return true;
}

static int worker(int argc,const char **argv)
{
    (void)argc; (void)argv;
    unsigned front=1;
    while (!atomic_load(&stopping)) {
        if (atomic_load(&middle)&READY) {
            front=atomic_exchange(&middle,front)&INDEX;
            const Snapshot *s=&slots[front];
            uint32_t now_ms;
            if (fresh(s,&now_ms)) {
                dispatched=false;
                live_tick(now_ms,s->json,queue_action);
                if (!dispatched && !s->pressure && !(atomic_load(&middle)&READY) && fresh(s,&now_ms))
                    live_push(now_ms,s->json);
            }
        }
        if (!atomic_load(&stopping)) OSSleepTicks(OSMillisecondsToTicks(40));
    }
    return 0;
}

bool live_worker_start(uint32_t opened_ms)
{
    if (started) return false;
    opened=opened_ms;
    back=0;
    atomic_store(&middle,2);
    atomic_store(&command_state,EMPTY);
    atomic_store(&stopping,0);
    if (!OSCreateThread(&thread,worker,0,NULL,stack+sizeof stack,sizeof stack,25,
                        OS_THREAD_ATTRIB_AFFINITY_ANY)) return false;
    OSSetThreadName(&thread,"WarpULive");
    started=true;
    ++generation;
    OSResumeThread(&thread);
    return true;
}

void live_worker_stop(void)
{
    if (!started) return;
    atomic_store(&stopping,1);
    OSJoinThread(&thread,NULL);
    started=false;
    memset(slots,0,sizeof slots);
    memset(&command,0,sizeof command);
}

void live_worker_step(uint32_t now_ms,const char *snapshot,
                      bool (*action)(const char *),bool pressure)
{
    if (!started) return;
    bool valid=now_ms-opened<LIVE_SESSION_MS;
    size_t n=valid && snapshot ? strnlen(snapshot,JSON_SIZE+1) : 0;
    valid=n>=2 && n<=JSON_SIZE && snapshot[0]=='{' && snapshot[n-1]=='}';
    unsigned phase=POSTED;
    bool claimed=atomic_compare_exchange_strong(&command_state,&phase,CLAIMED);
    Snapshot *s=&slots[back];
    s->ms=now_ms;
    s->published=OSGetSystemTime();
    s->pressure=pressure;
    // The pre-action state must not serve the client's next status request.
    // Replace any unread snapshot with a tombstone until the next menu poll.
    if (!claimed && valid) memcpy(s->json,snapshot,n+1);
    else s->json[0]=0;
    back=atomic_exchange(&middle,back|READY)&INDEX;
    if (!claimed) return;

    unsigned session=generation;
    char name[COMMAND_SIZE+1];
    memcpy(name,command.name,sizeof name);
    bool ok=valid && action && !late(command.posted,ACK_MS) && action(name);
    if (!started || generation!=session) return;
    phase=CLAIMED;
    if (!atomic_compare_exchange_strong(&command_state,&phase,ok ? ACCEPTED : REFUSED) &&
        phase==ABANDONED) atomic_store(&command_state,EMPTY);
}
