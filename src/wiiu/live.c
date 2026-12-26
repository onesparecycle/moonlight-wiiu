// SPDX-License-Identifier: GPL-3.0-or-later
#include "live.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string.h>
#ifndef __WIIU__
#include <fcntl.h>
#endif
#include <mbedtls/constant_time.h>
#include <mbedtls/entropy.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>

enum { HEADER=11, TAG_SIZE=32, MAX_ACTION=8, MAX_JSON=650 };
enum { LEASE_MS=30000, PUSH_MS=1000 };
static struct {
    int fd;
    int mode;
    uint32_t ip, mask, opened;
    uint64_t last;
    uint8_t key[16];
    char code[36];
    bool push_allowed;
    struct sockaddr_in subscriber;
    uint32_t renewed, sent;
    uint64_t push_seq,last_follow;
    uint8_t subscription[8];
} live={.fd=-1};

bool live_active(void) { return live.fd>=0; }
bool live_control(void) { return live.mode>0; }
bool live_qa(void) { return live.mode==2; }
const char *live_code(void) { return live.code; }
bool live_push_allowed(void) { return live.push_allowed; }

static void release_subscriber(void)
{
    memset(&live.subscriber,0,sizeof live.subscriber);
    // Keep the session-wide push sequence and rate limit across leases.
}

void live_allow_push(bool allow)
{
    live.push_allowed=live_active() && allow;
    if (!live.push_allowed) release_subscriber();
}

void live_close(void)
{
    if (live_active()) close(live.fd);
    mbedtls_platform_zeroize(&live,sizeof live);
    live.fd=-1;
}

static uint32_t number(const uint8_t a[4])
{
    return ((uint32_t)a[0]<<24) | ((uint32_t)a[1]<<16) | ((uint32_t)a[2]<<8) | a[3];
}

static bool local_unicast(uint32_t ip,uint32_t mask)
{
    uint32_t hosts=~mask;
    // Contiguous mask, at least two usable addresses. Reject network and broadcast.
    if (hosts<3 || (hosts & (hosts+1)) || !(ip&hosts) || (ip&hosts)==hosts) return false;
#if defined(WARPU_LIVE_TEST) && !defined(__WIIU__)
    if ((ip>>24)==127 && mask>=0xff000000u) return true;
#endif
    return ((ip>>24)==10 && mask>=0xff000000u) ||
           ((ip>>20)==0xac1 && mask>=0xfff00000u) ||
           ((ip>>16)==0xc0a8 && mask>=0xffff0000u);
}

static bool nonblocking(int fd)
{
#ifdef __WIIU__
    int on=1;
    return setsockopt(fd,SOL_SOCKET,SO_NONBLOCK,&on,sizeof on)==0;
#else
    int flags=fcntl(fd,F_GETFL);
    return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
#endif
}

bool live_open(const uint8_t ip[4],const uint8_t mask[4],int mode,uint32_t now_ms)
{
    if (mode<0 || mode>2) return false;
    if (live_active() || !ip || !mask || !local_unicast(number(ip),number(mask))) return false;
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons(LIVE_PORT)};
    memcpy(&addr.sin_addr,ip,4);
    live.fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if (live.fd<0 || !nonblocking(live.fd) ||
        bind(live.fd,(const struct sockaddr *)&addr,sizeof addr)<0) {
        live_close();
        return false;
    }
    mbedtls_entropy_context entropy;
    mbedtls_entropy_init(&entropy);
    int rc=mbedtls_entropy_func(&entropy,live.key,sizeof live.key);
    mbedtls_entropy_free(&entropy);
    if (rc || !mbedtls_md_info_from_type(MBEDTLS_MD_SHA256)) {
        live_close();
        return false;
    }
    const char digits[]="0123456789ABCDEF";
    char *p=live.code;
    for (size_t i=0;i<sizeof live.key;i++) {
        if (i && !(i%4)) *p++='-';
        *p++=digits[live.key[i]>>4];
        *p++=digits[live.key[i]&15];
    }
    *p=0;
    live.ip=number(ip);
    live.mask=number(mask);
    live.mode=mode;
    live.opened=now_ms;
    return true;
}

static bool tag(const uint8_t *bytes,size_t n,uint8_t out[TAG_SIZE])
{
    return mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                           live.key,sizeof live.key,bytes,n,out)==0;
}

static int required_mode(const char *action)
{
    static const char *const menu[]={
        "up","down","left","right","l","r","x","y","b",
        "settings","report","help","doctor","lab","games"
    };
    static const char *const qa[]={
        "apply","start","stop","restore","measure","smooth","response","quality",
        "inspect","probe","results","testpad",
        "normal","native","base","point","linear","gated","lim601","lim709","full601","full709","legacy","endref",
        "ndark","sdark","ngray","sgray","nred","sred","ngreen","sgreen","nblue","sblue","padlab","tap","cadence","physical","mtfpoint","mtfline","mtfgate"
    };
    if (!strcmp(action,"status")) return 0;
    for (size_t i=0;i<sizeof menu/sizeof menu[0];i++)
        if (!strcmp(action,menu[i])) return 1;
    for (size_t i=0;i<sizeof qa/sizeof qa[0];i++)
        if (!strcmp(action,qa[i])) return 2;
    return -1;
}

static size_t snapshot_size(uint32_t now_ms,const char *snapshot)
{
    if (!live_active()) return 0;
    if (now_ms-live.opened>=LIVE_SESSION_MS) { live_close(); return 0; }
    if (live.subscriber.sin_port && now_ms-live.renewed>=LEASE_MS) release_subscriber();
    if (!snapshot) return 0;
    size_t size=strnlen(snapshot,MAX_JSON+1);
    if (size<2 || size>MAX_JSON || snapshot[0]!='{' || snapshot[size-1]!='}') return 0;
    for (size_t i=0;i<size;i++) if ((unsigned char)snapshot[i]<32) return 0;
    return size;
}

void live_tick(uint32_t now_ms,const char *snapshot,bool (*action)(const char *))
{
    size_t size=snapshot_size(now_ms,snapshot);
    if (!size) return;

    // WQ1 or WF1 | big-endian sequence | command | HMAC-SHA256. An extra receive
    // byte catches truncated oversized packets. Keep malformed traffic bounded.
    for (int i=0;i<4;i++) {
        uint8_t request[HEADER+MAX_ACTION+TAG_SIZE+1],mac[TAG_SIZE];
        struct sockaddr_in from={0};
        socklen_t len=sizeof from;
        ssize_t n=recvfrom(live.fd,request,sizeof request,0,(struct sockaddr *)&from,&len);
        if (n<0) return;
        if (n<=HEADER+TAG_SIZE || n>HEADER+MAX_ACTION+TAG_SIZE ||
            len!=sizeof from || from.sin_family!=AF_INET || !from.sin_port) continue;
        // The signed message kind separates the ordinary client from a
        // simultaneous passive subscriber, with one replay counter per kind.
        bool subscription=!memcmp(request,"WF1",3);
        if (!subscription && memcmp(request,"WQ1",3)) continue;
        uint32_t peer=ntohl(from.sin_addr.s_addr);
        if (peer==live.ip || ((peer^live.ip)&live.mask) || !local_unicast(peer,live.mask)) continue;
        if (subscription && live.subscriber.sin_port &&
            (from.sin_port!=live.subscriber.sin_port ||
             from.sin_addr.s_addr!=live.subscriber.sin_addr.s_addr)) continue;
        size_t body=(size_t)n-TAG_SIZE;
        if (!tag(request,body,mac) || mbedtls_ct_memcmp(mac,request+body,TAG_SIZE)) continue;
        uint64_t seq=0;
        for (int j=3;j<HEADER;j++) seq=(seq<<8)|request[j];
        uint64_t *last=subscription ? &live.last_follow : &live.last;
        if (seq<=*last || memchr(request+HEADER,0,body-HEADER)) continue;
        request[body]=0;
        const char *name=(const char *)request+HEADER;
        bool follow=!strcmp(name,"follow");
        int required=required_mode(name);
        if (subscription ? (!follow && strcmp(name,"unfollow")) : required<0) continue;
        *last=seq;
        // Capture the original screen before invoking an eligible callback.
        uint8_t response[HEADER+1+MAX_JSON+TAG_SIZE];
        memcpy(response,request,HEADER);
        response[1]=subscription ? 'A' : 'R';
        if (subscription) {
            bool ok=live.push_allowed && (follow || live.subscriber.sin_port);
            if (ok && follow) {
                live.subscriber=from;
                live.renewed=now_ms;
                memcpy(live.subscription,request+3,sizeof live.subscription);
            } else if (ok) release_subscriber();
            response[HEADER]=ok;
            size=2;
            memcpy(response+HEADER+1,"{}",size);
        } else {
            memcpy(response+HEADER+1,snapshot,size);
            response[HEADER]=required==0 || (live.mode>=required && action && action(name));
        }
        if (!live_active() || *last!=seq) return;
        size_t used=HEADER+1+size;
        if (tag(response,used,response+used))
            sendto(live.fd,response,used+TAG_SIZE,0,(const struct sockaddr *)&from,sizeof from);
        return;
    }
}

void live_push(uint32_t now_ms,const char *snapshot)
{
    if (!live.push_allowed || !live.subscriber.sin_port ||
        (live.push_seq && now_ms-live.sent<PUSH_MS)) return;
    size_t size=snapshot_size(now_ms,snapshot);
    if (!size || !live.subscriber.sin_port) return;
    // WP1 | session push sequence | latest follow token | JSON | HMAC.
    // Always consume this slot, even if the socket would block.
    live.sent=now_ms;
    uint64_t seq=++live.push_seq;
    uint8_t packet[HEADER+8+MAX_JSON+TAG_SIZE]={'W','P','1'};
    for (int i=HEADER-1;i>=3;--i) { packet[i]=(uint8_t)seq; seq>>=8; }
    memcpy(packet+HEADER,live.subscription,8);
    memcpy(packet+HEADER+8,snapshot,size);
    size_t used=HEADER+8+size;
    if (tag(packet,used,packet+used))
        sendto(live.fd,packet,used+TAG_SIZE,0,
               (const struct sockaddr *)&live.subscriber,sizeof live.subscriber);
}
