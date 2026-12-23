// SPDX-License-Identifier: GPL-3.0-or-later
#include "live.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int moves;
static bool navigate(const char *action)
{
    // Deliberately permissive for known QA actions. Transport must reject
    // requests above the local mode before this callback gets a chance.
    if (!strcmp(action,"doctor")) return false;
    moves++;
    return true;
}

int main(int argc,char **argv)
{
    int mode=argc>1 ? argv[1][0]-'0' : 0;
    bool manual=argc>2 && !strcmp(argv[2],"step");
    const uint8_t ip[]={127,0,0,2}, mask[]={255,255,255,0};
    assert(!live_active() && !*live_code() && !live_control() && !live_qa());
    assert(!live_open(ip,mask,-1,0) && !live_open(ip,mask,3,0));
    assert(!live_open((uint8_t[]){203,0,113,1},mask,true,0));
    assert(!live_open(ip,(uint8_t[]){255,0,255,0},true,0));
    assert(!live_open(ip,(uint8_t[]){0,0,0,0},true,0));
    assert(!live_open((uint8_t[]){127,0,0,255},mask,true,0));
    uint32_t base=UINT32_MAX-10;
    assert(live_open(ip,mask,2,base) && live_control() && live_qa() && strlen(live_code())==35);
    assert(!live_push_allowed());
    live_allow_push(true);
    assert(live_push_allowed());
    assert(!live_open(ip,mask,false,base));
    live_tick(base+LIVE_SESSION_MS-1,NULL,NULL);
    assert(live_active());
    live_tick(base+LIVE_SESSION_MS,NULL,NULL);
    assert(!live_active() && !*live_code() && !live_control() && !live_qa());
    assert(!live_push_allowed());
    assert(live_open(ip,mask,mode,manual ? base : 0));
    assert(!live_push_allowed());
    if (argc>2) live_allow_push(true);
    assert(live_control()==(mode>0) && live_qa()==(mode==2));
    assert(!live_open(ip,mask,2,0) && live_qa()==(mode==2));
    // Test harness only. A private pipe hands a fresh test key to test.py.
    puts(live_code());
    fflush(stdout);
    if (manual) {
        // Advance the clock independently of the network. The production
        // transport never sees these local test-harness commands.
        unsigned t;
        char op;
        while (scanf(" %c %u",&op,&t)==2) {
            if (op=='a') live_allow_push(t!=0);
            else if (op=='t') live_tick(base+t,"{\"ok\":1}",navigate);
            else if (op=='p') live_push(base+t,"{\"ok\":1}");
            else if (op=='n') live_push(base+t,NULL);
            else if (op=='b') live_push(base+t,"{\"ok\":\n1}");
            else assert(0);
            puts("ok"); fflush(stdout);
        }
        live_close();
        return 0;
    }
    for(uint32_t t=0;t<10000;++t) {
        char snapshot[64];
        snprintf(snapshot,sizeof snapshot,"{\"moves\":%d}",moves);
        live_tick(t,snapshot,navigate);
        live_push(t,snapshot);
        usleep(1000);
    }
    live_close();
}
