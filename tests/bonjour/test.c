// SPDX-License-Identifier: GPL-3.0-or-later
// Native UDP round trip. Redirect both endpoints exclusively to loopback.
// The client uses its own nonblocking socket, DNS encoder and parser.
#include "bonjour.h"
#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int peer;
static struct sockaddr_in local, remote;
static const IpNetwork home={{192,168,84,66},{255,255,255,0}};
static const uint8_t pc[4]={192,168,84,111};
static uint8_t source[4]={192,168,84,111};
static int port=5353, sent, closed, ttl_retries;
static enum { OK, SOCKET_ERROR, BIND_ERROR, SEND_ERROR, AGAIN, RECEIVE_ERROR } failure;
static int new_socket(int family, int type, int protocol)
{
    assert(family==AF_INET && type==SOCK_DGRAM);
    return failure==SOCKET_ERROR ? -1 : socket(family,type,protocol);
}

static int bind_local(int fd, const struct sockaddr *addr, socklen_t len)
{
    assert(len==sizeof local);
    memcpy(&local,addr,len);
    assert(local.sin_port==0 && local.sin_family==AF_INET);
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if (failure==BIND_ERROR) return -1;
    int rc=bind(fd,(struct sockaddr *)&local,len);
    assert(!rc && !getsockname(fd,(struct sockaddr *)&local,&len));
    assert(ntohs(local.sin_port)>1023 && ntohs(local.sin_port)!=5353);
    return rc;
}

static int option_local(int fd, int level, int option, const void *value, socklen_t len)
{
    assert(level==IPPROTO_IP && option==IP_MULTICAST_TTL);
    if (len==sizeof(unsigned char)) {
        assert(*(const unsigned char *)value==255);
        errno=EINVAL;
        return -1;
    }
    ++ttl_retries;
    assert(len==sizeof(int) && *(const int *)value==255);
    return setsockopt(fd,level,option,value,len);
}

static ssize_t send_local(int fd, const void *buf, size_t n, int flags,
                          const struct sockaddr *addr, socklen_t len)
{
    struct sockaddr_in dest;
    assert(len==sizeof dest);
    memcpy(&dest,addr,len);
    assert(dest.sin_family==AF_INET && dest.sin_port==htons(5353));
    assert(dest.sin_addr.s_addr==htonl(UINT32_C(0xe00000fb)));
    assert((fcntl(fd,F_GETFL)&O_NONBLOCK) && n>=12 && n<=1200);
    if (failure==SEND_ERROR || failure==AGAIN) {
        errno=failure==AGAIN ? EAGAIN : ENETDOWN;
        return -1;
    }
    ++sent;
    return sendto(fd,buf,n,flags,(struct sockaddr *)&remote,sizeof remote);
}

static ssize_t receive_local(int fd, void *buf, size_t n, int flags,
                             struct sockaddr *from, socklen_t *len)
{
    if (failure==RECEIVE_ERROR) { errno=ENETDOWN; return -1; }
    ssize_t rc=recvfrom(fd,buf,n,flags,from,len);
    if (rc>=0) {
        assert(*len==sizeof remote);
        struct sockaddr_in addr;
        memcpy(&addr,from,*len);
        assert(addr.sin_addr.s_addr==htonl(INADDR_LOOPBACK));
        assert(addr.sin_port==remote.sin_port);
        // Only the originating LAN socket tuple is simulated.
        addr.sin_port=htons((unsigned short)port);
        memcpy(&addr.sin_addr.s_addr,source,4);
        memcpy(from,&addr,*len);
    }
    return rc;
}

static int close_local(int fd)
{
    assert(fd>=0 && fd!=peer);
    ++closed;
    return close(fd);
}

#define socket new_socket
#define bind bind_local
#define setsockopt option_local
#define sendto send_local
#define recvfrom receive_local
#define close close_local
#include "bonjour.c"
#undef close
#undef recvfrom
#undef sendto
#undef setsockopt
#undef bind
#undef socket

static uint8_t query[1200], response[9100];
static size_t qlen;

static void read_query(int type)
{
    struct pollfd ready={.fd=peer,.events=POLLIN};
    assert(poll(&ready,1,300)==1);
    struct sockaddr_in sender={0};
    socklen_t len=sizeof sender;
    ssize_t n=recvfrom(peer,query,sizeof query,0,(struct sockaddr *)&sender,&len);
    assert(n>=16 && len==sizeof sender && local.sin_port==sender.sin_port);
    assert(query[0] || query[1]); // Nonzero transaction for legacy unicast.
    assert(query[2]==0 && query[3]==0 && query[4]==0 && query[5]>=1);
    size_t i=12;
    while (i<(size_t)n && query[i]) i+=1+query[i];
    assert(i+4<(size_t)n && query[i+1]==0 && query[i+2]==type);
    qlen=(size_t)n;
}

static void queue_packet(size_t n)
{
    assert(sendto(peer,response,n,0,(struct sockaddr *)&local,sizeof local)==(ssize_t)n);
}

static void response_start(unsigned answers)
{
    memcpy(response,query,qlen);
    response[2]=0x84;
    response[7]=(uint8_t)answers;
}

static size_t direct_response(const uint8_t ip[4])
{
    response_start(1);
    static const uint8_t answer[]={0xc0,12,0,1,0,1,0,0,0,10,0,4};
    memcpy(response+qlen,answer,sizeof answer);
    memcpy(response+qlen+sizeof answer,ip,4);
    return qlen+sizeof answer+4;
}

static size_t browse_response(void)
{
    // One instance, its service port (47989), and its IPv4 address.
    response_start(3);
    uint8_t rr[]={
        0xc0,12,0,12,0,1,0,0,0,10,0,6,3,'B','o','x',0xc0,12,
        0xc0,(uint8_t)(qlen+12),0,33,0,1,0,0,0,10,0,17,0,0,0,0,0xbb,0x75,
        3,'b','o','x',5,'l','o','c','a','l',0,
        0xc0,(uint8_t)(qlen+36),0,1,0,1,0,0,0,10,0,4,192,168,84,111
    };
    memcpy(response+qlen,rr,sizeof rr);
    return qlen+sizeof rr;
}

static Bonjour session;

static void discovery(void)
{
    bonjour_close(&session);
    assert(!closed);
    assert(bonjour_open(&session,&home,NULL,0));
    read_query(12);
    assert(ttl_retries==1 && !bonjour_poll(&session,0));
    size_t n=browse_response();
    queue_packet(n-1);
    assert(!bonjour_poll(&session,1));
    queue_packet(n);
    assert(bonjour_poll(&session,2));
    assert(session.count==1 && !strcmp(session.hosts[0].host,"box.local"));
    assert(session.hosts[0].port==47989 && !memcmp(session.hosts[0].ip,pc,4));
    queue_packet(n);
    assert(!bonjour_poll(&session,3));
    // A goodbye removes an address. A repeat announcement revives it.
    response[n-7]=0; queue_packet(n);
    assert(bonjour_poll(&session,4) && !session.count);
    response[n-7]=10; queue_packet(n);
    assert(bonjour_poll(&session,5) && session.count==1);
    bonjour_close(&session);
    assert(!session.active && !session.failed && session.count==1 && closed==1);
    bonjour_close(&session);
    assert(closed==1 && !bonjour_poll(&session,9999));
}

static void lookup(void)
{
    assert(!bonjour_open(&session,&home,"external.example",0));
    assert(!session.active && session.failed && !session.count);
    assert(bonjour_open(&session,&home,"box.local.",0));
    read_query(1);
    size_t len=direct_response(pc);
    port=5533; queue_packet(len);
    assert(!bonjour_poll(&session,1)); port=5353;
    uint8_t invalid[][4]={{0,0,0,0},{224,0,0,251},{192,168,84,0},
        {192,168,84,255},{192,168,84,66},{127,0,0,1},{192,168,24,111},{8,8,8,8}};
    for (size_t i=0;i<sizeof invalid/4;i++) {
        memcpy(source,invalid[i],4);
        queue_packet(len);
        assert(!bonjour_poll(&session,2));
    }
    memcpy(source,pc,4);
    response[1]^=1; queue_packet(len); response[1]^=1;
    queue_packet(sizeof response);
    assert(!bonjour_poll(&session,3));
    for (size_t i=0;i<sizeof invalid/4;i++) {
        queue_packet(direct_response(invalid[i]));
        assert(!bonjour_poll(&session,4) && !session.count);
    }
    // A queued burst cannot monopolize an entire frame.
    for (int i=0;i<4;i++) queue_packet(1);
    queue_packet(direct_response(pc));
    assert(!bonjour_poll(&session,5) && !session.count);
    assert(bonjour_poll(&session,6) && session.count==1);
    assert(!session.hosts[0].port && !memcmp(session.hosts[0].ip,pc,4));
    int before=closed;
    assert(bonjour_open(&session,NULL,session.hosts[0].host,0));
    assert(!session.count && closed==before+1);
    read_query(1);
    const uint8_t other[]={10,3,7,9};
    queue_packet(direct_response(other));
    assert(!bonjour_poll(&session,7));
    queue_packet(direct_response(pc));
    assert(bonjour_poll(&session,8) && session.count==1);
    bonjour_close(&session);
    assert(bonjour_open(&session,&home,"box.local",0));
    read_query(1);
    queue_packet(direct_response(pc));
    assert(bonjour_poll(&session,1) && session.count==1);
    uint8_t second[]={192,168,84,222};
    queue_packet(direct_response(second));
    assert(bonjour_poll(&session,2) && session.count==2);
    assert(bonjour_poll(&session,2500) && !session.active && session.count==2);
}

static void lifetime(void)
{
    uint32_t base=UINT32_MAX-900;
    int before=sent;
    assert(bonjour_open(&session,&home,NULL,base));
    read_query(12);
    assert(!bonjour_poll(&session,base+50) && sent==before+1);
    assert(!bonjour_poll(&session,base+1000)); read_query(12);
    assert(!bonjour_poll(&session,base+2000)); read_query(12);
    assert(!bonjour_poll(&session,base+2499));
    assert(bonjour_poll(&session,base+2500) && !session.active && !session.failed);
    assert(sent==before+3 && !session.count);
    assert(bonjour_open(&session,&home,NULL,0)); read_query(12);
    before=sent;
    assert(!bonjour_poll(&session,2150)); read_query(12);
    assert(!bonjour_poll(&session,2200) && sent==before+1);
    bonjour_close(&session);
    for (int i=0;i<32;i++) {
        assert(bonjour_open(&session,&home,NULL,0));
        read_query(12);
        bonjour_close(&session);
    }
    int start=closed;
    for (failure=SOCKET_ERROR;failure<=SEND_ERROR;failure++) {
        assert(!bonjour_open(&session,&home,NULL,1));
        assert(session.failed && !session.active && !session.count);
    }
    assert(closed==start+2);
    failure=AGAIN;
    assert(bonjour_open(&session,&home,NULL,0));
    failure=OK;
    assert(!bonjour_poll(&session,1000)); read_query(12);
    failure=RECEIVE_ERROR;
    assert(bonjour_poll(&session,1200) && !session.active && session.failed);
    assert(closed==start+3);
    failure=OK;
    assert(bonjour_open(&session,&home,NULL,0)); read_query(12);
    failure=SEND_ERROR;
    assert(bonjour_poll(&session,1000) && session.failed && !session.active);
    assert(closed==start+4);
}

int main(void)
{
    alarm(5);
    peer=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    assert(peer>=0);
    remote.sin_family=AF_INET;
    remote.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(peer,(struct sockaddr *)&remote,sizeof remote));
    socklen_t size=sizeof remote;
    assert(!getsockname(peer,(struct sockaddr *)&remote,&size));
    discovery();
    lookup();
    lifetime();
    close(peer);
    puts("Bonjour loopback browse, local lookup, source checks, cancellation and timeout passed");
}
