// SPDX-License-Identifier: GPL-3.0-or-later
#include "pc_list.h"
#include "host_key.h"
#include "ip_hints.h"

enum { STANDARD_PORT=47989, CAPACITY=PC_SLOTS+MDNS_MAX_HOSTS };

typedef struct {
    char ip[16];
    bool local;
    int group;
} Endpoint;

typedef struct {
    int best, rank;
    bool matched, focused;
} Group;

static int limit(int n, int size)
{
    return n<0 ? 0 : n>size ? size : n;
}

static void copy(char *out, size_t capacity, const char *s)
{
    size_t n=0;
    while (s && n+1<capacity && s[n]) { out[n]=s[n]; ++n; }
    out[n]=0;
}

static bool local_name(const MdnsHost *host)
{
    return memchr(host->host,0,sizeof host->host) && mdns_local_name(host->host);
}

// Prefer a usable service, then sort by numeric address for a deterministic
// choice across multiple NICs. A stable tie-break handles aliases on one NIC.
static bool better(const MdnsHost *a, const MdnsHost *b)
{
    if ((a->port==STANDARD_PORT)!=(b->port==STANDARD_PORT)) return a->port==STANDARD_PORT;
    int order=memcmp(a->ip,b->ip,4);
    if (order) return order<0;
    if (a->port!=b->port) return a->port<b->port;
    if (local_name(a)!=local_name(b)) return local_name(a);
    order=strncmp(a->host,b->host,sizeof a->host);
    return order ? order<0 : strncmp(a->name,b->name,sizeof a->name)<0;
}

static void annotate(PcRow *r, const MdnsHost *h, const Endpoint *e)
{
    if (r->slot<0) {
        copy(r->host,sizeof r->host,e->local ? h->host : e->ip);
        size_t n=strlen(r->host);
        if (n && r->host[n-1]=='.') r->host[n-1]=0;
        for (char *p=r->host; *p; ++p)
            if (*p>='A' && *p<='Z') *p=(char)(*p+'a'-'A');
    }
    if (!r->name[0]) copy(r->name,sizeof r->name,h->name);
    copy(r->ip,sizeof r->ip,e->ip);
    r->port=h->port;
}

void pc_list_update(PcList *list, const PcSaved *saved, int saved_count,
                    const MdnsHost *found, int found_count)
{
    if (!list) return;
    int n=found ? limit(found_count,MDNS_MAX_HOSTS) : 0;
    int slots=saved ? limit(saved_count,PC_SLOTS) : 0;
    int old_count=limit(list->count,CAPACITY);
    int selected=list->selected;
    PcRow previous={.slot=-1};
    if (selected>=0 && selected<old_count) previous=list->rows[selected];

    // An address can have several DNS names, and a DNS name can have several
    // addresses. Merge the connected components, never the friendly labels.
    Endpoint endpoints[MDNS_MAX_HOSTS];
    Group groups[MDNS_MAX_HOSTS];
    for (int i=0;i<n;++i) {
        Endpoint *e=&endpoints[i];
        ip_format(found[i].ip,e->ip);
        e->local=local_name(&found[i]);
        e->group=i;
        groups[i]=(Group){.best=-1,.rank=CAPACITY};
        for (int j=0;j<i;++j) {
            if (memcmp(found[i].ip,found[j].ip,4) &&
                !(e->local && endpoints[j].local && host_same(found[i].host,found[j].host))) continue;
            int alias=endpoints[j].group;
            if (alias==e->group) continue;
            for (int k=0;k<=i;++k)
                if (endpoints[k].group==alias) endpoints[k].group=e->group;
        }
    }

    // Remember display order and selection before overwriting any old rows.
    for (int i=0;i<n;++i) {
        const Endpoint *e=&endpoints[i];
        Group *g=&groups[e->group];
        if (g->best<0 || better(&found[i],&found[g->best])) g->best=i;
    }
    for (int j=0;j<old_count;++j) {
        const PcRow *r=&list->rows[j];
        if (r->steam) continue;
        int match=-1;
        for (int i=0;i<n;++i) {
            const Endpoint *e=&endpoints[i];
            // Prefer a stable DNS name over a reassigned DHCP address.
            if (e->local && host_same(r->host,found[i].host)) { match=e->group; break; }
            if (!strcmp(r->ip,e->ip)) match=e->group;
        }
        if (match<0) continue;
        Group *g=&groups[match];
        if (j<g->rank) g->rank=j;
        if (j==selected) g->focused=true;
    }

    list->count=0;
    int focus=-1;
    for (int s=0;s<slots;++s) {
        const PcSaved *p=&saved[s];
        if (!p->address || !*p->address) continue;
        int row=list->count++;
        PcRow *r=&list->rows[row];
        *r=(PcRow){.slot=s,.steam=p->steam,.paired=p->paired};
        copy(r->host,sizeof r->host,p->address);
        copy(r->name,sizeof r->name,p->name);
        if ((focus<0 || previous.slot==s) && previous.steam==r->steam &&
            host_same(previous.host,r->host)) focus=row;
        if (p->steam) continue;
        // A saved literal cannot follow a different NIC via an alias. Multiple
        // profiles for one server remain individually selectable.
        int best=-1;
        for (int i=0;i<n;++i) {
            const Endpoint *e=&endpoints[i];
            if (strcmp(p->address,e->ip) && !(e->local && host_same(p->address,found[i].host))) continue;
            Group *g=&groups[e->group];
            g->matched=true;
            if (g->focused && focus<0) focus=row;
            if (best<0 || better(&found[i],&found[best])) best=i;
        }
        if (best>=0) annotate(r,&found[best],&endpoints[best]);
    }

    // Previously visible discoveries retain their order. New hosts follow.
    for (;;) {
        int next=-1;
        for (int i=0;i<n;++i)
            if (groups[i].best>=0 && !groups[i].matched &&
                (next<0 || groups[i].rank<groups[next].rank)) next=i;
        if (next<0) break;
        Group *g=&groups[next];
        g->matched=true;
        if (g->focused && focus<0) focus=list->count;
        PcRow *r=&list->rows[list->count++];
        *r=(PcRow){.slot=-1};
        annotate(r,&found[g->best],&endpoints[g->best]);
    }
    list->selected=focus>=0 ? focus : limit(selected,list->count ? list->count-1 : 0);
}
