// SPDX-License-Identifier: GPL-3.0-or-later
#include "mdns.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Fabricated DNS-SD replies. No host files, sockets or SDK are involved.
static Mdns m;
static MdnsHost results[MDNS_MAX_HOSTS];
static uint8_t packet[1600], query[1200];
static size_t pos, size_offset;
static const uint8_t ip[] = {192,168,41,33};
static const uint8_t other[] = {192,168,41,44};
static const char name[] = "Den PC.1";
static const uint8_t first_query[] = {
    0x31,0x24,0,0,0,1,0,0,0,0,0,0,9,'_','n','v','s','t','r','e','a','m',
    4,'_','t','c','p',5,'l','o','c','a','l',0,0,12,0,1
};

static void byte(unsigned v) { assert(pos < sizeof packet); packet[pos++] = (uint8_t)v; }
static void word(unsigned n) { byte(n >> 8); byte(n); }
static void label(const char *text)
{
    size_t n = strlen(text);
    assert(n <= 63);
    byte((unsigned)n);
    while (*text) byte((uint8_t)*text++);
}
static void local(const char *host) { label(host); label("local"); byte(0); }
static void service(void) { label("_nvstream"); local("_tcp"); }
static void instance(void) { label(name); service(); }
static void start(void)
{
    memset(packet,0,sizeof packet);
    pos = 0; word(0x3124); word(0x8400); pos = 12;
}
static void rr(unsigned type, unsigned ttl)
{
    ++packet[7];
    word(type); word(type == 12 ? 1 : 0x8001); word(0); word(ttl);
    size_offset = pos; word(0);
}
static void end_rr(void)
{
    size_t n = pos - size_offset - 2;
    packet[size_offset] = (uint8_t)(n >> 8);
    packet[size_offset+1] = (uint8_t)n;
}
static void ptr(unsigned ttl)
{
    start(); service(); rr(12,ttl); instance(); end_rr();
}
static void srv(unsigned ttl, unsigned port)
{
    start(); instance(); rr(33,ttl);
    word(0); word(0); word(port); local("Den-PC"); end_rr();
}
static void addr(const char *host, unsigned ttl, const uint8_t a[4])
{
    local(host); rr(1,ttl);
    for (int i=0; i<4; ++i) byte(a[i]);
    end_rr();
}
static void answer(const char *host, unsigned ttl, const uint8_t a[4])
{
    start(); addr(host,ttl,a);
}
static size_t count(void) { return mdns_results(&m,results,MDNS_MAX_HOSTS); }
static bool feed(void) { return mdns_feed(&m,packet,pos); }

static void queries(void)
{
    assert(!mdns_local_name(NULL));
    const char *invalid[] = {"","host","127.0.0.1","local.","x.local..","host.local.test",
        "x..local",".local",".x.local","http://x.local","-pc.local","a-.local",
        "pc .local","pc.local:47989","_nvstream._tcp.other","192.0.2.1",
        "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz.local"};
    for (size_t i=0; i<sizeof invalid/sizeof *invalid; ++i) {
        assert(!mdns_start(&m,invalid[i],0));
        assert(!mdns_query(&m,0,query,sizeof query));
        assert(!count());
    }
    assert(mdns_local_name("one.Two_3.LOCAL."));
    assert(mdns_start(&m,NULL,0x3124));
    assert(!mdns_query(&m,0,query,sizeof first_query-1));
    assert(mdns_query(&m,0,query,sizeof first_query)==sizeof first_query);
    assert(!memcmp(first_query,query,sizeof first_query));
    assert(mdns_start(&m,"host.local.",0x3124));
    const uint8_t expected[] = {0x31,0x24,0,0,0,1,0,0,0,0,0,0,
        4,'h','o','s','t',5,'l','o','c','a','l',0,0,1,0,1};
    assert(mdns_query(&m,0,query,sizeof query)==sizeof expected);
    assert(!memcmp(query,expected,sizeof expected));
    char full[256];
    memset(full,'x',sizeof full);
    full[63]=full[127]=full[191]='.';
    strcpy(full+247,".local");
    assert(mdns_start(&m,full,1));
    assert(mdns_query(&m,0,query,sizeof query)==271);
    assert(!mdns_query(&m,0,query,270));
    full[247]='y'; strcpy(full+248,".local.");
    assert(!mdns_local_name(full));
}

static void split_records(void)
{
    assert(mdns_start(&m,NULL,0x3124));
    ptr(120); assert(feed() && !count());
    size_t n=mdns_query(&m,1,query,sizeof query);
    assert(n>sizeof first_query && query[5]==2 && query[n-3]==33);
    assert(query[sizeof first_query]==strlen(name)); // Literal dot stays in a single label
    assert(mdns_query(&m,1,query,sizeof first_query)==sizeof first_query && query[5]==1);
    srv(120,48000); assert(feed() && !count());
    n=mdns_query(&m,2,query,sizeof query);
    assert(n>sizeof first_query && query[5]==2 && query[n-3]==1);
    answer("DEN-pc",120,ip); assert(feed() && feed() && count()==1);
    assert(!strcmp(results[0].name,name) && !strcmp(results[0].host,"Den-PC.local"));
    assert(results[0].port==48000 && !memcmp(results[0].ip,ip,4));
    assert(mdns_query(&m,3,query,sizeof query)==sizeof first_query);
    answer("Den-pc",120,other); assert(feed() && count()==2);
    assert(mdns_results(&m,results,1)==1);
    answer("den-PC",0,ip); assert(feed() && count()==1 && !memcmp(results[0].ip,other,4));
    srv(0,48000); assert(feed() && !count());
    srv(30,47989); assert(feed() && count()==1);
    ptr(0); assert(feed() && !count());
    ptr(30); assert(feed() && count()==1);
    assert(mdns_start(&m,NULL,0x3124));
    answer("Den-pc",10,ip); assert(feed() && !count());
    srv(30,47989); assert(feed() && !count());
    ptr(30); assert(feed() && count()==1);
    assert(mdns_start(&m,"den-pc.local.",0x3124) && !count());
    answer("Other",20,ip); assert(feed() && !count());
    answer("DEN-PC",25,ip); assert(feed() && count()==1 && results[0].port==0);
    answer("den-pc",0,ip); assert(feed() && !count());
}

static void combined_packet(void)
{
    // One echoed question, one answer, three additional records. Names refer
    // to earlier suffixes, including a label ending in another pointer.
    memcpy(packet,first_query,sizeof first_query);
    pos=sizeof first_query;
    packet[2]=0x84;
    word(0xc00c); rr(12,10);
    unsigned instance_offset=(unsigned)pos;
    label(name); word(0xc00c); end_rr();
    word(0xc000+instance_offset); rr(16,10); byte(0); end_rr();
    word(0xc000+instance_offset); rr(33,10);
    word(0); word(0); word(47989);
    unsigned host_offset=(unsigned)pos;
    label("Desk"); word(0xc000+27); end_rr();
    word(0xc000+host_offset); rr(1,10);
    for (int i=0; i<4; ++i) byte(ip[i]);
    end_rr();
    packet[7]=1; packet[11]=3;
}

static void compressed(void)
{
    assert(mdns_start(&m,NULL,0x3124));
    combined_packet();
    for (size_t n=0; n<pos; ++n) assert(!mdns_feed(&m,packet,n) && !count());
    assert(feed() && count()==1);
    assert(!strcmp(results[0].host,"Desk.local"));
    assert(!strcmp(results[0].name,name) && !memcmp(results[0].ip,ip,4));
    assert(mdns_start(&m,NULL,0)); packet[0]=packet[1]=0;
    assert(feed() && count()==1);
    // Replay single-byte changes under sanitizers. The parser must be
    // bounded and a rejected packet must never mutate earlier state.
    combined_packet();
    for (size_t i=0; i<pos; ++i) {
        uint8_t saved=packet[i];
        for (int j=0; j<256; ++j) {
            assert(mdns_start(&m,NULL,0x3124));
            packet[i]=(uint8_t)j;
            Mdns before=m;
            if (!feed()) assert(!memcmp(&before,&m,sizeof m));
            assert(count()<=MDNS_MAX_HOSTS);
        }
        packet[i]=saved;
    }
}

static void invalid_packets(void)
{
    assert(mdns_start(&m,"den-pc.local",0x3124));
    answer("den-pc",20,ip); packet[1]^=1; assert(!feed());
    for (unsigned flags=1; flags<=3; ++flags) {
        answer("den-pc",20,ip);
        if (flags==1) packet[2]=0;
        if (flags==2) packet[2]|=2;
        if (flags==3) packet[3]=3;
        assert(!feed());
    }
    answer("den-pc",20,ip); packet[12]=0xc0; packet[13]=12; assert(!feed());
    answer("den-pc",20,ip); packet[12]=0x40; assert(!feed());
    answer("den-pc",20,ip); packet[12]=0xc0; packet[13]=140; assert(!feed());
    answer("den-pc",20,ip); packet[size_offset+1]=3; assert(!feed());
    // Malformed trailing record must not publish the valid first one.
    answer("den-pc",20,ip); packet[7]=2; word(0xc00c);
    assert(!feed() && !count());
    assert(!mdns_feed(NULL,packet,pos) && !mdns_feed(&m,NULL,pos));
    assert(!mdns_start(NULL,NULL,0));
    assert(!mdns_query(&m,0,NULL,12) && !mdns_results(&m,NULL,1));
    answer("den-pc",20,ip); packet[size_offset-5]=3;
    assert(feed() && !count()); // Wrong RR class
}

static void advertised(const char *title, const char *target, unsigned port)
{
    start();
    service(); rr(12,120); label(title); service(); end_rr();
    label(title); service(); rr(33,120);
    word(0); word(0); word(port); local(target); end_rr();
    addr(target,120,ip);
    assert(feed());
}

static void aliases(void)
{
    assert(mdns_start(&m,NULL,0x3124));
    advertised("Игровой ПК.2","desktop",47989);
    assert(count()==1 && !strcmp(results[0].name,"Игровой ПК.2"));
    advertised("Another interface","DESKTOP",47989);
    assert(count()==1);  // Same endpoint and port
    advertised("Other port","Desktop",48009);
    assert(count()==2 && results[1].port==48009);
    answer("Desktop",0,ip);
    assert(feed() && !count());
    // Each alias needs the same A record. Send a single A next to PTR.
    size_t follow=mdns_query(&m,1,query,sizeof query);
    assert(follow>sizeof first_query && query[5]==2 && query[follow-3]==1);
    answer("desktop",12,ip); assert(feed() && count()==2);
    advertised("No port","desk2",0);
    advertised("Wrong\tname","desk3",47989);
    advertised("Backslash.\\.works","name with spaces",47989);
    advertised("Invalid\xC0\x80","desk4",47989);
    advertised("Invalid\xED\xA0\x80","desk5",47989);
    advertised("Invalid\xF0","desk6",47989);
    advertised("Invalid\xE2\x80\xAE","desk7",47989);
    assert(count()==2);
    // A standalone SRV and A do not suffice. The PTR has to list the
    // requested service, and the instance must be exactly one label.
    assert(mdns_start(&m,NULL,0x3124));
    srv(120,47989); assert(feed());
    answer("den-pc",20,ip); assert(feed());
    ptr(120); packet[14]='x'; assert(feed() && !count());
    start(); service(); rr(12,120); label("one"); instance(); end_rr();
    assert(feed() && !count());
    ptr(120); assert(feed() && count()==1);
    // Restart clears all state. Capacity is bounded even when more answers arrive.
    assert(mdns_start(&m,NULL,0x3124));
    for (unsigned i=0; i<40; ++i) {
        char title[16];
        snprintf(title,sizeof title,"TV-%u",i);
        advertised(title,title,47989);
    }
    assert(count()==MDNS_MAX_HOSTS && !strcmp(results[7].name,"TV-7"));
    assert(mdns_start(&m,"desk.local",0x3124));
    start();
    for (uint8_t i=1; i<=40; ++i) {
        uint8_t address[4]={10,0,0,i};
        addr("desk",120,address);
    }
    assert(feed() && count()==MDNS_MAX_HOSTS && results[7].ip[3]==8);
}

int main(void)
{
    queries();
    split_records();
    compressed();
    invalid_packets();
    aliases();
    puts("mDNS browsing, direct local queries, compressed and split replies, TTL and malformed inputs passed");
}
