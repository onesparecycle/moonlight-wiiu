// SPDX-License-Identifier: GPL-3.0-or-later
#include "mdns.h"
#include <string.h>

// RFC 6762 one-shot IPv4 queries, RFC 6763 service browse. All DNS integers
// are in network order. Avoid unaligned loads, bit fields and libc locale.
enum { A = 1, PTR = 12, SRV = 33, DNS_IN = 1, HEADER = 12 };
#define ITEMS(a) (sizeof(a) / sizeof((a)[0]))

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)((unsigned)p[0]*256u + p[1]);
}

static void put16(uint8_t *p, uint16_t n)
{
    p[0]=(uint8_t)(n>>8);
    p[1]=(uint8_t)n;
}

static int lower(int c) { return c>='A' && c<='Z' ? c+'a'-'A' : c; }

static bool same(const char *a, const char *b)
{
    while (*a && lower(*a)==lower(*b)) { ++a; ++b; }
    return *a==*b;
}

static bool host_byte(unsigned c)
{
    return (c>='a' && c<='z') || (c>='A' && c<='Z') ||
           (c>='0' && c<='9') || c=='-' || c=='_';
}

bool mdns_local_name(const char *s)
{
    if (!s || !*s) return false;
    size_t i=0, label=0;
    for (; i<=253; ++i) {
        if (s[i] && s[i]!='.') {
            if (!host_byte((uint8_t)s[i])) return false;
            continue;
        }
        if (i==label || i-label>63 || s[label]=='-' || s[i-1]=='-') return false;
        if (!s[i] || !s[i+1]) return label && i-label==5 &&
            (same(s+label,"local") || same(s+label,"local."));
        label=i+1;
    }
    return false;
}

bool mdns_start(Mdns *m, const char *target, uint16_t id)
{
    if (!m) return false;
    if (target && !mdns_local_name(target)) {
        m->active=false;
        return false;
    }
    size_t n=target ? strlen(target) : 0;
    if (n && target[n-1]=='.') --n;
    if (n) memmove(m->target,target,n);
    m->target[n]=0;
    memset(m->instances,0,sizeof m->instances);
    memset(m->addresses,0,sizeof m->addresses);
    m->id=id;
    m->active=true;
    return true;
}

// The first label of a DNS-SD instance may contain literal dots. Keep it
// separate from the DNS host and service suffix throughout the round trip.
static size_t question(uint8_t *p, size_t cap, const char *instance,
                       const char *suffix, uint16_t type)
{
    size_t len=instance ? strlen(instance)+1 : 0;
    size_t total=len+strlen(suffix)+6;
    if (cap<total) return 0;
    if (instance) {
        *p++=(uint8_t)(len-1);
        memcpy(p,instance,len-1);
        p+=len-1;
    }
    while (*suffix) {
        size_t n=strcspn(suffix,".");
        *p++=(uint8_t)n;
        memcpy(p,suffix,n);
        p+=n;
        suffix+=n;
        if (*suffix) ++suffix;
    }
    *p++=0;
    put16(p,type);
    put16(p+2,DNS_IN);
    return total;
}

static bool resolved(const Mdns *m, const char *host)
{
    for (size_t j=0; j<ITEMS(m->addresses); ++j)
        if (same(m->addresses[j].host,host)) return true;
    return false;
}

size_t mdns_query(const Mdns *m, unsigned round, uint8_t *out, size_t cap)
{
    if (!m || !m->active || !out || cap<HEADER) return 0;
    memset(out,0,HEADER);
    put16(out,m->id);
    bool direct=m->target[0]!=0;
    size_t n=question(out+HEADER,cap-HEADER,NULL,direct ? m->target : MDNS_SERVICE,direct ? A : PTR);
    if (!n) return 0;
    size_t pos=HEADER+n;
    out[5]=1;
    if (!round || direct) return pos;

    // Include unresolved dependencies in retries. Rotate which records go
    // first so several long names can fit over multiple bounded packets.
    for (size_t i=0; i<ITEMS(m->instances); ++i) {
        size_t k=(i+(round-1u)*5u)%ITEMS(m->instances);
        const struct MdnsInstance *s=&m->instances[k];
        if (!s->listed) continue;
        if (!s->port) n=question(out+pos,cap-pos,s->name,MDNS_SERVICE,SRV);
        else {
            if (resolved(m,s->host)) continue;
            bool asked=false;
            for (size_t j=0; j<k; ++j)
                if (m->instances[j].listed && same(m->instances[j].host,s->host)) asked=true;
            if (asked) continue;
            n=question(out+pos,cap-pos,NULL,s->host,A);
        }
        if (n) { pos+=n; ++out[5]; }
    }
    return pos;
}

// Decode to length-prefixed labels (maximum 255 octets including the root).
// Each pointer shortens the readable prefix. This rejects cycles, forward
// references, and a label that overlaps the pointer referring to it.
typedef struct { uint8_t bytes[255]; } WireName;

static bool unpack(const uint8_t *p, size_t end, size_t *cursor, WireName *out)
{
    size_t pos=*cursor, limit=pos, used=0;
    unsigned jumps=0;
    while (pos<end) {
        unsigned n=p[pos++];
        if ((n&0xc0)==0xc0) {
            if (pos==end || jumps==32) return false;
            size_t ref=(n&0x3f)*256u+p[pos++];
            if (ref<HEADER || ref>=limit) return false;
            if (!jumps++) *cursor=pos;
            end=limit;
            limit=pos=ref;
            continue;
        }
        if (n>63 || n>end-pos || used+n+1>sizeof out->bytes) return false;
        out->bytes[used++]=(uint8_t)n;
        if (!n) {
            if (!jumps) *cursor=pos;
            return true;
        }
        memcpy(out->bytes+used,p+pos,n);
        used+=n;
        pos+=n;
    }
    return false;
}

static bool hostname(const uint8_t *wire, char out[254])
{
    size_t used=0;
    while (*wire) {
        unsigned n=*wire++;
        if (used) out[used++]='.';
        for (unsigned i=0; i<n; ++i) {
            if (!host_byte(*wire)) return false;
            out[used++]=(char)*wire++;
        }
    }
    out[used]=0;
    return mdns_local_name(out);
}

static bool service(const uint8_t *wire)
{
    // Match whole labels, so "_nvstream._tcp" in a single label cannot match.
    const char *part=MDNS_SERVICE;
    while (*wire) {
        unsigned n=*wire++;
        for (unsigned i=0; i<n; ++i)
            if (!*part || *part=='.' || lower(*part++)!=lower(*wire++)) return false;
        if (*part=='.') ++part;
        else return !*part && !*wire;
    }
    return false;
}

// Keep the display label separate from the DNS address. Preserve printable
// UTF-8 verbatim, but disallow invalid scalars, controls and bidi overrides.
static bool display_label(const uint8_t *p, size_t n)
{
    size_t i=0;
    while (i<n) {
        uint32_t c=p[i++];
        if (c>=128) {
            if (c<0xc2 || c>0xf4) return false;
            unsigned more=c<0xe0 ? 1u : c<0xf0 ? 2u : 3u;
            if (more>n-i) return false;
            c &= 0x7fu >> (more+1);
            for (unsigned j=0; j<more; ++j) {
                if ((p[i]&0xc0)!=0x80) return false;
                c=(c<<6)|(p[i++]&0x3fu);
            }
            if ((more==2 && c<0x800) || (more==3 && c<0x10000) ||
                (c>=0xd800 && c<=0xdfff) || c>0x10ffff) return false;
        }
        if (c<32 || (c>=127 && c<160) || (c>=0x2028 && c<=0x202e) ||
            (c>=0x2066 && c<=0x2069)) return false;
    }
    return true;
}

static bool instance(const WireName *n, char out[64])
{
    unsigned len=n->bytes[0];
    if (!len || !service(n->bytes+len+1) || !display_label(n->bytes+1,len)) return false;
    memcpy(out,n->bytes+1,len);
    out[len]=0;
    return true;
}

static void remember_address(Mdns *m, const char *host, const uint8_t *ip, bool alive)
{
    if (*m->target && !same(m->target,host)) return;
    struct MdnsAddress *slot=NULL;
    for (size_t i=0; i<ITEMS(m->addresses); ++i) {
        struct MdnsAddress *a=&m->addresses[i];
        if (!a->host[0] && !slot) slot=a;
        if (same(a->host,host) && !memcmp(a->ip,ip,4)) {
            if (!alive) a->host[0]=0;
            return;
        }
    }
    if (!alive || !slot) return;
    strcpy(slot->host,host);
    memcpy(slot->ip,ip,4);
}

static void remember_instance(Mdns *m, const char *name, const char *host,
                              uint16_t port, bool alive)
{
    struct MdnsInstance *slot=NULL;
    for (size_t i=0; i<ITEMS(m->instances); ++i) {
        struct MdnsInstance *s=&m->instances[i];
        if (same(s->name,name)) { slot=s; break; }
        if (!s->name[0] && !slot && alive) slot=s;
    }
    if (!slot) return;
    if (!slot->name[0]) strcpy(slot->name,name);
    if (!host) slot->listed=alive;
    else if (alive) {
        slot->port=port;
        strcpy(slot->host,host);
    } else if (slot->port==port && same(slot->host,host)) {
        slot->port=0;
        slot->host[0]=0;
    }
    if (!slot->listed && !slot->port) slot->name[0]=0;
}

// First pass validates every field and compression pointer we will use.
// Only the second pass changes the cache, keeping malformed packets atomic
// without copying a full discovery window onto the Wii U stack.
static bool records(Mdns *m, const uint8_t *p, size_t len)
{
    size_t pos=HEADER;
    unsigned questions=get16(p+4);
    unsigned total=(unsigned)get16(p+6)+get16(p+8)+get16(p+10);
    if (!total || total>128 || questions>64) return false;
    WireName owner, data;
    for (unsigned i=0; i<questions; ++i) {
        if (!unpack(p,len,&pos,&owner) || len-pos<4) return false;
        pos+=4;
    }
    for (unsigned i=0; i<total; ++i) {
        if (!unpack(p,len,&pos,&owner) || len-pos<10) return false;
        unsigned type=get16(p+pos), cls=get16(p+pos+2)&0x7fffu;
        bool alive=get16(p+pos+4) || get16(p+pos+6);
        unsigned size=get16(p+pos+8);
        pos+=10;
        if (size>len-pos) return false;
        size_t end=pos+size;
        char host[254], name[64];
        if (cls==DNS_IN && type==A) {
            if (size!=4) return false;
            if (m && hostname(owner.bytes,host)) remember_address(m,host,p+pos,alive);
        } else if (cls==DNS_IN && type==PTR) {
            if (!unpack(p,end,&pos,&data) || pos!=end) return false;
            if (m && !*m->target && service(owner.bytes) && instance(&data,name))
                remember_instance(m,name,NULL,0,alive);
        } else if (cls==DNS_IN && type==SRV) {
            if (size<7) return false;
            uint16_t port=get16(p+pos+4);
            pos+=6;
            if (!unpack(p,end,&pos,&data) || pos!=end) return false;
            if (m && !*m->target && port && instance(&owner,name) && hostname(data.bytes,host))
                remember_instance(m,name,host,port,alive);
        }
        pos=end;
    }
    return pos==len;
}

bool mdns_feed(Mdns *m, const uint8_t *p, size_t len)
{
    if (!m || !m->active || !p || len<HEADER || len>9000 || get16(p)!=m->id) return false;
    // Require a complete successful standard response. Some legacy unicast
    // replies omit AA, so do not insist on that flag.
    if ((get16(p+2)&0xfa0fu)!=0x8000u) return false;
    return records(NULL,p,len) && records(m,p,len);
}

size_t mdns_results(const Mdns *m, MdnsHost *out, size_t cap)
{
    if (!m || !m->active || !out || !cap) return 0;
    size_t count=0;
    bool direct=*m->target!=0;
    for (size_t i=0; i<(direct ? 1 : ITEMS(m->instances)); ++i) {
        const struct MdnsInstance *s=&m->instances[i];
        if (!direct && (!s->listed || !s->port)) continue;
        const char *target=direct ? m->target : s->host;
        uint16_t port=direct ? 0 : s->port;
        for (size_t j=0; j<ITEMS(m->addresses); ++j) {
            const struct MdnsAddress *a=&m->addresses[j];
            if (!same(target,a->host)) continue;
            bool duplicate=false;
            for (size_t k=0; k<count; ++k)
                if (out[k].port==port && same(target,out[k].host) && !memcmp(out[k].ip,a->ip,4))
                    duplicate=true;
            if (duplicate) continue;
            MdnsHost *h=&out[count++];
            strcpy(h->host,target);
            strcpy(h->name,direct ? "" : s->name);
            h->port=port;
            memcpy(h->ip,a->ip,4);
            if (count==cap) return count;
        }
    }
    return count;
}
