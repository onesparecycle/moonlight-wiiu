// SPDX-License-Identifier: GPL-3.0-or-later
#include "pair_history.h"
#include "host_key.h"
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef MOONLIGHT_WIIU_PATH
#define MOONLIGHT_WIIU_PATH "/vol/external01/wiiu/apps/moonlight"
#endif
#define PAIR_DIR MOONLIGHT_WIIU_PATH "/runtime"
#define PAIR_FILE PAIR_DIR "/paired-hosts.bin"
#define PAIR_TMP PAIR_DIR "/paired-hosts.tmp"

enum { HISTORY_LIMIT=16, HISTORY_WIDTH=256 };
// Fixed-size, byte-only disk format. No timestamps, hardware IDs or keys.
static struct {
    char magic[4];
    char names[HISTORY_LIMIT][HISTORY_WIDTH];
    unsigned char check[2];
} history;
static int count;
static bool loaded, dirty;

static bool valid_name(const char *s)
{
    if (!s || !*s) return false;
    size_t n=strnlen(s,HISTORY_WIDTH);
    if (n>254) return false;
    if (s[n-1]=='.') --n;
    if (!n || n>253) return false;
    bool numeric=true, octets=true;
    int fields=0;
    for (size_t i=0; i<n;) {
        size_t start=i;
        unsigned value=0;
        for (; i<n && s[i]!='.'; ++i) {
            unsigned char c=s[i];
            if (c>='0' && c<='9') {
                if (value<=255) value=value*10+c-'0';
            } else if ((c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_' || c=='-')
                numeric=false;
            else return false;
        }
        size_t len=i-start;
        if (!len || len>63 || s[start]=='-' || s[i-1]=='-') return false;
        if (len>3 || value>255 || (len>1 && s[start]=='0')) octets=false;
        ++fields;
        if (i<n && ++i==n) return false;
    }
    return !numeric || (fields==4 && octets);
}

// Detect accidental damage, including valid-looking edits to an address.
static uint16_t checksum(void)
{
    const unsigned char *p=(const unsigned char *)history.names;
    unsigned a=0, b=0;
    for (size_t i=0; i<sizeof history.names; ++i) {
        a=(a+p[i])%255;
        b=(b+a)%255;
    }
    return (uint16_t)((b<<8)|a);
}

static int find_host(const char *name)
{
    for (int i=0; i<count; ++i)
        if (host_same(history.names[i],name)) return i;
    return -1;
}

static void load_once(void)
{
    if (loaded) return;
    loaded=true;
    FILE *f=fopen(PAIR_FILE,"rb");
    if (!f) return;
    bool ok=fread(&history,1,sizeof history,f)==sizeof history && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(history.magic,"WPH1",4) ||
        checksum()!=(history.check[0]<<8 | history.check[1])) goto invalid;
    for (int i=0; i<HISTORY_LIMIT; ++i) {
        const char *name=history.names[i];
        size_t n=strnlen(name,HISTORY_WIDTH);
        if (n==HISTORY_WIDTH) goto invalid;
        for (size_t j=n+1; j<HISTORY_WIDTH; ++j) if (name[j]) goto invalid;
        if (!n) continue;
        if (i!=count || !valid_name(name) || find_host(name)>=0) goto invalid;
        ++count;
    }
    return;
invalid:
    count=0;
    memset(&history,0,sizeof history);
}

static void persist(void)
{
    if (mkdir(PAIR_DIR,0700) && access(PAIR_DIR,F_OK)) return;
    unlink(PAIR_TMP);
    int fd=open(PAIR_TMP,O_WRONLY|O_CREAT|O_EXCL,0600);
    if (fd<0) return;
    memcpy(history.magic,"WPH1",4);
    uint16_t check=checksum();
    history.check[0]=(unsigned char)(check>>8);
    history.check[1]=(unsigned char)check;
    bool ok=write(fd,&history,sizeof history)==(ssize_t)sizeof history;
    if (close(fd)) ok=false;
    if (ok && rename(PAIR_TMP,PAIR_FILE)==0) dirty=false;
    else unlink(PAIR_TMP);
}

bool pair_history_seen(const char *address)
{
    if (!valid_name(address)) return false;
    load_once();
    return find_host(address)>=0;
}

void pair_history_record(const char *address, bool paired)
{
    if (!valid_name(address)) return;
    load_once();
    int slot=find_host(address);
    if (paired && slot<0) {
        // FIFO eviction keeps repeated status checks from rewriting the SD.
        if (count==HISTORY_LIMIT) {
            memmove(history.names,history.names+1,(--count)*HISTORY_WIDTH);
            memset(history.names[count],0,HISTORY_WIDTH);
        }
        memcpy(history.names[count++],address,strlen(address)+1);
        dirty=true;
    } else if (!paired && slot>=0) {
        memmove(history.names+slot,history.names+slot+1,(count-slot-1)*HISTORY_WIDTH);
        memset(history.names[--count],0,HISTORY_WIDTH);
        dirty=true;
    }
    // A read-only card still gets correct in-memory status for this run.
    if (dirty) persist();
}
