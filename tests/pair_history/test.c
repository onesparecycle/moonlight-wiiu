// SPDX-License-Identifier: GPL-3.0-or-later
#include "pair_history.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#undef rename
extern int rename(const char *, const char *);

#define DB "runtime/paired-hosts.bin"
#define TMP "runtime/paired-hosts.tmp"
static bool fail;
static int writes;

int mock_rename(const char *from, const char *to)
{
    assert(!strcmp(from,"./" TMP) && !strcmp(to,"./" DB));
    ++writes;
    return fail ? -1 : rename(from,to);
}

static void expect_pair(void)
{
    assert(pair_history_seen("lab.local"));
    assert(pair_history_seen("LAB.Local."));
    assert(pair_history_seen("192.168.0.5"));
    assert(!pair_history_seen("lab.local.evil"));
    assert(!pair_history_seen("LAB"));
    assert(!pair_history_seen("192.168.0.51"));
}

int main(int argc, char **argv)
{
    assert(argc==2);
    const char *mode=argv[1];
    if (!strcmp(mode,"empty")) {
        char long_name[300];
        memset(long_name,'a',sizeof long_name-1);
        long_name[sizeof long_name-1]=0;
        const char *bad[]={NULL,"",".","x..y","http://lab","\n",long_name,
                           "bad label","user@lab","192.168.0.999","-test","test-"};
        for (size_t i=0; i<sizeof bad/sizeof *bad; ++i) {
            pair_history_record(bad[i],true);
            assert(!pair_history_seen(bad[i]));
        }
        pair_history_record("missing.local",false);
        assert(!writes && access("runtime",F_OK)!=0);
    } else if (!strcmp(mode,"add")) {
        pair_history_record("Lab.Local.",true);
        pair_history_record("192.168.0.5",true);
        pair_history_record("LAB.local",true);
        expect_pair();
        struct stat st;
        assert(!stat(DB,&st) && !(st.st_mode&077) && st.st_size<4200);
        assert(!stat("runtime",&st) && !(st.st_mode&077));
        assert(writes==2 && access(TMP,F_OK)!=0);
    } else if (!strcmp(mode,"read")) {
        expect_pair();
        pair_history_record("LAB.local",true);
        assert(!writes);
    } else if (!strcmp(mode,"rename-error")) {
        fail=true;
        pair_history_record("lab.local",false);
        assert(!pair_history_seen("lab.local") && access(TMP,F_OK)!=0);
        assert(writes==1);
    } else if (!strcmp(mode,"forget")) {
        pair_history_record("LAB.LOCAL",false);
        pair_history_record("LAB.LOCAL.",false);
        assert(!pair_history_seen("lab.local") && writes==1);
    } else if (!strcmp(mode,"forgotten")) {
        assert(!pair_history_seen("lab.local") && pair_history_seen("192.168.0.5"));
    } else if (!strcmp(mode,"limit") || !strcmp(mode,"newest") || !strcmp(mode,"rejected")) {
        char name[32];
        for (int i=0;i<18;i++) {
            snprintf(name,sizeof name,"pc-%d.local",i);
            if (!strcmp(mode,"limit")) pair_history_record(name,true);
            else assert(pair_history_seen(name)==(i>=2 && !strcmp(mode,"newest")));
        }
        assert(!pair_history_seen("192.168.0.5"));
    } else if (!strcmp(mode,"hot")) {
        expect_pair();
        assert(!unlink(DB));
        expect_pair();
        assert(!writes);
    } else if (!strcmp(mode,"read-only")) {
        pair_history_record("local.test",true);
        assert(pair_history_seen("LOCAL.TEST"));
        pair_history_record("local.test",false);
        assert(!pair_history_seen("local.test") && !writes);
    } else assert(0);
}
