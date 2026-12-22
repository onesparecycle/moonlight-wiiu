// SPDX-License-Identifier: GPL-3.0-or-later
#include "bonjour.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#ifndef __WIIU__
#include <fcntl.h>
#endif

enum {
    MDNS_PORT = 5353,
    QUERY_CAP = 1200,
    MAX_PACKETS_PER_POLL = 4,
    ROUND_MS = 1000,
    WINDOW_MS = 2500
};

static bool nonblocking(int fd)
{
#ifdef __WIIU__
    int enable=1;
    return setsockopt(fd,SOL_SOCKET,SO_NONBLOCK,&enable,sizeof enable)==0;
#else
    int flags=fcntl(fd,F_GETFL);
    return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
#endif
}

static bool transient(void)
{
    return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;
}

void bonjour_close(Bonjour *b)
{
    if (b && b->active) {
        close(b->fd);
        b->fd=-1;
        b->active=false;
    }
}

static bool fail(Bonjour *b)
{
    bonjour_close(b);
    b->failed=true;
    return false;
}

// RFC 6762 §§5.1 and 6.7. Our ephemeral source port requests a unicast
// response on this socket. No multicast listener or background thread.
static bool send_question(Bonjour *b)
{
    size_t n=mdns_query(&b->model,b->round,b->packet,QUERY_CAP);
    if (!n) return false;
    struct sockaddr_in group={
        .sin_family=AF_INET, .sin_port=htons(MDNS_PORT),
        .sin_addr={.s_addr=htonl(UINT32_C(0xe00000fb))}
    };
    ssize_t written=sendto(b->fd,b->packet,n,0,(const struct sockaddr *)&group,sizeof group);
    return written==(ssize_t)n || (written<0 && transient());
}

bool bonjour_open(Bonjour *b, const IpNetwork *net, const char *target, uint32_t now_ms)
{
    if (!b) return false;
    // Allow reusing the session with a hostname from its previous results.
    IpNetwork local_net=net ? *net : (IpNetwork){0};
    char name[255]; // Allow an absolute DNS name with a trailing dot.
    bool valid=!target || (mdns_local_name(target) && strlen(target)<sizeof name);
    if (target && valid) strcpy(name,target);
    bonjour_close(b);
    memset(b,0,sizeof *b);
    b->fd=-1;
    if (!valid) return fail(b);
    b->net=local_net;
    b->fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if (b->fd<0) return fail(b);
    b->active=true;
    struct sockaddr_in local={.sin_family=AF_INET};
    socklen_t len=sizeof local;
    if (!nonblocking(b->fd) ||
        bind(b->fd,(const struct sockaddr *)&local,sizeof local)<0 ||
        getsockname(b->fd,(struct sockaddr *)&local,&len)<0 || len!=sizeof local ||
        ntohs(local.sin_port)<1024 || ntohs(local.sin_port)==MDNS_PORT)
        return fail(b);
    // Let the OS choose the active route. Some stacks only accept the
    // single-byte TTL option, others only an int. Keep the link-local
    // multicast default if neither option exists.
    unsigned char hops=255;
    if (setsockopt(b->fd,IPPROTO_IP,IP_MULTICAST_TTL,&hops,sizeof hops)<0) {
        int ttl=255;
        (void)setsockopt(b->fd,IPPROTO_IP,IP_MULTICAST_TTL,&ttl,sizeof ttl);
    }
    uint16_t id=(uint16_t)(ntohs(local.sin_port)^now_ms^(now_ms>>16));
    b->started_ms=now_ms;
    if (!mdns_start(&b->model,target ? name : NULL,id ? id : 1) || !send_question(b))
        return fail(b);
    return true;
}

static bool allowed(const IpNetwork *net, const uint8_t ip[4])
{
    IpKind kind=ip_classify(net,ip);
    if (kind!=IP_PRIVATE && kind!=IP_LINK_LOCAL) return false;
    return ip_prefix_bits(net)<0 || ip_same_subnet(net,ip);
}

static bool seen_sender(const Bonjour *b, const uint8_t ip[4])
{
    for (unsigned i=0;i<b->peer_count;i++)
        if (!memcmp(b->peers[i],ip,4)) return true;
    return false;
}

static bool update_hosts(Bonjour *b)
{
    const size_t cap=sizeof b->candidates/sizeof b->candidates[0];
    size_t n=mdns_results(&b->model,b->candidates,cap);
    int count=0;
    bool changed=false;
    for (size_t i=0;i<n && count<MDNS_MAX_HOSTS;i++) {
        const MdnsHost *host=&b->candidates[i];
        if (!allowed(&b->net,host->ip)) continue;
        // A missing mask is not evidence that every private IP is nearby.
        if (ip_prefix_bits(&b->net)<0 && !seen_sender(b,host->ip)) continue;
        int j=0;
        while (j<count && (host->port!=b->hosts[j].port || memcmp(host->ip,b->hosts[j].ip,4))) ++j;
        if (j<count) continue;
        MdnsHost *old=&b->hosts[count++];
        if (old->port!=host->port || memcmp(old->ip,host->ip,4) ||
            strcmp(old->name,host->name) || strcmp(old->host,host->host)) {
            *old=*host;
            changed=true;
        }
    }
    changed |= b->count!=count;
    b->count=count;
    return changed;
}

bool bonjour_poll(Bonjour *b, uint32_t now_ms)
{
    if (!b || !b->active) return false;
    uint32_t elapsed=now_ms-b->started_ms;
    if (elapsed>=WINDOW_MS) {
        bonjour_close(b);
        return true;
    }
    bool received=false;
    for (int i=0;i<MAX_PACKETS_PER_POLL;i++) {
        struct sockaddr_in from={0};
        socklen_t len=sizeof from;
        ssize_t n=recvfrom(b->fd,b->packet,sizeof b->packet,0,(struct sockaddr *)&from,&len);
        if (n<0) {
            if (transient()) break;
            fail(b);
            return true;
        }
        // The extra byte above the parser limit also detects truncation.
        if (len!=sizeof from || from.sin_family!=AF_INET || from.sin_port!=htons(MDNS_PORT) ||
            (size_t)n>=sizeof b->packet) continue;
        uint8_t ip[4];
        memcpy(ip,&from.sin_addr.s_addr,4);
        if (!allowed(&b->net,ip) || !mdns_feed(&b->model,b->packet,(size_t)n)) continue;
        if (!seen_sender(b,ip) && b->peer_count<sizeof b->peers/sizeof b->peers[0])
            memcpy(b->peers[b->peer_count++],ip,4);
        received=true;
    }
    bool changed=received && update_hosts(b);
    // Skip missed rounds after a slow frame rather than sending a burst.
    unsigned round=elapsed/ROUND_MS;
    if (round>b->round) {
        b->round=round;
        if (!send_question(b)) {
            fail(b);
            return true;
        }
    }
    return changed;
}
