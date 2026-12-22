// SPDX-License-Identifier: GPL-3.0-or-later
#include "wake.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef MOONLIGHT_WIIU_PATH
#define MOONLIGHT_WIIU_PATH "/vol/external01/wiiu/apps/moonlight"
#endif
#define DIR MOONLIGHT_WIIU_PATH "/runtime"
#define FILE_PATH DIR "/wake-hosts.bin"
#define TEMP_PATH DIR "/wake-hosts.tmp"
#define MAX_HOSTS 16
struct record { char address[256]; uint8_t mac[6]; };
struct database { char magic[4]; struct record entries[MAX_HOSTS]; };

static bool valid_address(const char *s) {
    if (!s || !*s || strlen(s)>=256) return false;
    for (; *s; ++s) if ((unsigned char)*s <= 32 || (unsigned char)*s >= 127) return false;
    return true;
}
static int hexval(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    if (c>='A' && c<='F') return c-'A'+10;
    return -1;
}
static bool parse_mac(const char *s, uint8_t mac[6]) {
    if (!s || strlen(s)!=17 || (s[2]!=':' && s[2]!='-')) return false;
    char sep=s[2]; unsigned nonzero=0;
    for (int i=0; i<6; ++i) {
        int a=hexval(s[3*i]), b=hexval(s[3*i+1]);
        if (a<0 || b<0 || (i<5 && s[3*i+2]!=sep)) return false;
        mac[i]=(uint8_t)(16*a+b); nonzero |= mac[i];
    }
    return nonzero && !(mac[0]&1); // Reject zero and multicast/broadcast addresses.
}
static void read_database(struct database *db) {
    memset(db,0,sizeof *db);
    FILE *f=fopen(FILE_PATH,"rb");
    if (!f) return;
    bool ok=fread(db,1,sizeof *db,f)==sizeof *db && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(db->magic,"WOL1",4)) memset(db,0,sizeof *db);
    for (int i=0;i<MAX_HOSTS;++i) {
        struct record *r=&db->entries[i];
        if (!memchr(r->address,0,sizeof r->address) || !valid_address(r->address) ||
            (r->mac[0]&1) || !(r->mac[0]|r->mac[1]|r->mac[2]|r->mac[3]|r->mac[4]|r->mac[5]))
            memset(r,0,sizeof *r);
    }
}
bool wake_remember(const char *address, const char *mac_text) {
    uint8_t mac[6];
    if (!valid_address(address) || !parse_mac(mac_text,mac)) return false;
    struct database db; read_database(&db);
    int slot=-1;
    for (int i=0;i<MAX_HOSTS;++i) if (!strcmp(db.entries[i].address,address)) { slot=i; break; }
    if (slot>=0 && !memcmp(db.entries[slot].mac,mac,6)) return true;
    if (slot<0) for (int i=0;i<MAX_HOSTS;++i) if (!db.entries[i].address[0]) { slot=i; break; }
    if (slot<0) return false;
    memcpy(db.magic,"WOL1",4);
    snprintf(db.entries[slot].address,sizeof db.entries[slot].address,"%s",address);
    memcpy(db.entries[slot].mac,mac,6);
    if (mkdir(DIR,0700) && access(DIR,F_OK)) return false;
    int out=open(TEMP_PATH,O_WRONLY|O_CREAT|O_TRUNC,0600);
    if (out<0) return false;
    FILE *f=fdopen(out,"wb");
    if (!f) { close(out); remove(TEMP_PATH); return false; }
    bool ok=fwrite(&db,1,sizeof db,f)==sizeof db && fflush(f)==0;
    if (fclose(f)) ok=false;
    if (ok && rename(TEMP_PATH,FILE_PATH)==0) return true;
    remove(TEMP_PATH); return false;
}
WakeResult wake_send(const char *address) {
    if (!valid_address(address)) return WAKE_UNKNOWN;
    struct database db; read_database(&db);
    const uint8_t *mac=NULL;
    for (int i=0;i<MAX_HOSTS;++i) if (!strcmp(db.entries[i].address,address)) { mac=db.entries[i].mac; break; }
    if (!mac) return WAKE_UNKNOWN;
    uint8_t packet[102]; memset(packet,255,6);
    for (int i=0;i<16;++i) memcpy(packet+6+6*i,mac,6);
    int fd=socket(AF_INET,SOCK_DGRAM,0), enabled=1;
    if (fd<0) return WAKE_SEND_FAILED;
    WakeResult result=WAKE_SEND_FAILED;
    if (!setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&enabled,sizeof enabled)) {
        struct sockaddr_in dest={0}; dest.sin_family=AF_INET; dest.sin_port=htons(9);
        dest.sin_addr.s_addr=htonl(INADDR_BROADCAST);
        if (sendto(fd,packet,sizeof packet,0,(struct sockaddr *)&dest,sizeof dest)==sizeof packet) result=WAKE_SENT;
    }
    close(fd);
    return result;
}
