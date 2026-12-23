// SPDX-License-Identifier: GPL-3.0-or-later
// Share the translation unit only to place deterministic barriers at handoffs.
#include "../../src/wiiu/live_worker.c"
#include <stdio.h>
#include <stdlib.h>

static pthread_t owner;
static atomic_uint ticks,pushes,last_ms,callback_result,advance_ms,delta_ms;
static atomic_bool hold_poll,send_action;
static unsigned applied;

static void wait_value(atomic_uint *field,unsigned value)
{
    for (int i=0;i<2000 && atomic_load(field)!=value;i++) usleep(1000);
    assert(atomic_load(field)==value);
}

void live_tick(uint32_t ms,const char *json,bool (*queue)(const char *))
{
    assert(!pthread_equal(owner,pthread_self()));
    assert(ms-opened<LIVE_SESSION_MS);
    char copy[651];
    strcpy(copy,json);
    assert(json[0]=='{' && json[strlen(json)-1]=='}');
    atomic_store(&last_ms,ms);
    atomic_fetch_add(&offset_ms,atomic_exchange(&advance_ms,0));
    atomic_fetch_add(&ticks,1);
    while (atomic_load(&hold_poll)) usleep(1000);
    assert(!strcmp(copy,json)); // The main thread can have published thousands.
    if (atomic_exchange(&send_action,false)) {
        bool ok=queue("measure");
        atomic_store(&callback_result,ok ? 1u : 2u);
    }
}

void live_push(uint32_t ms,const char *json)
{
    assert(!pthread_equal(owner,pthread_self()));
    assert(ms-atomic_load(&last_ms)<FRESH_MS && json[0]=='{');
    atomic_store(&delta_ms,ms-atomic_load(&last_ms));
    assert(ms-opened<LIVE_SESSION_MS);
    atomic_fetch_add(&pushes,1);
}

static bool accept(const char *name)
{
    assert(pthread_equal(owner,pthread_self()) && !strcmp(name,"measure"));
    ++applied;
    return true;
}
static bool refuse(const char *name)
{
    accept(name);
    return false;
}
static bool slow(const char *name)
{
    accept(name);
    atomic_fetch_add(&offset_ms,300);
    wait_value(&callback_result,2); // Worker gave up before main returned.
    assert(atomic_load(&command_state)==ABANDONED);
    return true;
}
static bool shutdown_inside_action(const char *name)
{
    accept(name);
    live_worker_stop();
    assert(live_worker_start(0));
    return true;
}

static void request(unsigned ms)
{
    atomic_store(&callback_result,0);
    atomic_store(&send_action,true);
    live_worker_step(ms,"{}",accept,false);
    wait_value(&command_state,POSTED);
}

int main(void)
{
    owner=pthread_self();
    fail_create=true;
    assert(!live_worker_start(0));
    live_worker_step(1,"{}",accept,false);
    live_worker_stop();
    assert(!joins && !atomic_load(&ticks));
    fail_create=false;
    assert(live_worker_start(0) && !live_worker_start(0));

    atomic_store(&advance_ms,50);
    live_worker_step(1,"{}",accept,false);
    wait_value(&pushes,1);
    assert(atomic_load(&delta_ms)>=50);
    usleep(100000);
    assert(atomic_load(&ticks)==1); // No repeat without a new publication.
    live_worker_step(2,"{}",accept,true);
    wait_value(&ticks,2);
    usleep(65000);
    assert(atomic_load(&pushes)==1);

    // Hold transport while the producer steps. Only the latest state survives.
    atomic_store(&hold_poll,true);
    live_worker_step(3,"{}",accept,false);
    wait_value(&ticks,3);
    char json[651]; memset(json,'a',sizeof json);
    json[0]='{'; json[649]='}'; json[650]=0;
    for (unsigned i=4;i<=10004;i++) {
        json[1]='a'+i%26;
        live_worker_step(i,json,accept,false);
    }
    memset(json,'?',sizeof json); // caller's buffer is no longer needed
    atomic_store(&hold_poll,false);
    wait_value(&pushes,2);
    assert(atomic_load(&last_ms)-10004u<FRESH_MS);
    assert(atomic_load(&ticks)==4);

    // Stale data must not be sent after worker starvation.
    atomic_store(&hold_poll,true);
    live_worker_step(10005,"{}",accept,false);
    wait_value(&ticks,5);
    live_worker_step(10006,"{}",accept,false);
    atomic_fetch_add(&offset_ms,301);
    atomic_store(&hold_poll,false);
    usleep(100000);
    assert(atomic_load(&ticks)==5 && atomic_load(&pushes)==2);

    request(10007);
    live_worker_step(10008,"{}",accept,false);
    wait_value(&callback_result,1);
    assert(applied==1);
    usleep(65000);
    assert(atomic_load(&ticks)==6 && atomic_load(&pushes)==2);

    request(10009);
    live_worker_step(10010,"{}",refuse,false);
    wait_value(&callback_result,2);
    assert(applied==2);
    request(10011);
    live_worker_step(10012,"{}",NULL,false);
    wait_value(&callback_result,2);
    assert(applied==2);

    request(10013);
    wait_value(&callback_result,2); // No main-thread poll within 250 ms.
    unsigned before=atomic_load(&ticks);
    live_worker_step(10014,"{}",accept,false);
    wait_value(&ticks,before+1);
    assert(atomic_load(&last_ms)-10014u<FRESH_MS);
    assert(applied==2);
    request(10015);
    live_worker_step(10016,"{}",slow,false);
    assert(atomic_load(&command_state)==EMPTY && applied==3);
    request(10017);
    live_worker_step(10018,"{}",accept,false);
    wait_value(&callback_result,1);
    assert(applied==4);

    request(10019);
    live_worker_step(LIVE_SESSION_MS,"{}",accept,false);
    wait_value(&callback_result,2);
    assert(applied==4);
    unsigned count=atomic_load(&ticks);
    unsigned sent=atomic_load(&pushes);
    // A snapshot that was valid at tick must not cross expiry during push.
    atomic_store(&advance_ms,100);
    live_worker_step(LIVE_SESSION_MS-100,"{}",accept,false);
    wait_value(&ticks,++count);
    usleep(65000);
    assert(atomic_load(&pushes)==sent);
    live_worker_step(LIVE_SESSION_MS+1,"{}",accept,false);
    usleep(70000);
    live_worker_stop();
    assert(atomic_load(&ticks)==count && joins==1);

    assert(live_worker_start(UINT32_MAX-40));
    live_worker_step(60,"{}",accept,false); // Wrapping timestamp
    wait_value(&ticks,count+1);
    assert(atomic_load(&last_ms)-60u<FRESH_MS);
    request(70);
    live_worker_stop(); // Wake a pending request, with no approval.
    live_worker_stop();
    assert(joins==2 && applied==4 && atomic_load(&callback_result)==2);

    assert(live_worker_start(0));
    request(80);
    live_worker_step(81,"{}",shutdown_inside_action,false);
    assert(joins==3 && applied==5 && atomic_load(&command_state)==EMPTY);
    request(82);
    live_worker_step(83,"{}",accept,false);
    wait_value(&callback_result,1);
    live_worker_stop();
    assert(joins==4 && applied==6);
    puts("PASS Live worker handoff, pressure, expiry, cancellation and repeated joins");
}
