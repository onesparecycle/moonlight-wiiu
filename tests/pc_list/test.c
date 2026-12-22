// SPDX-License-Identifier: GPL-3.0-or-later
#include "pc_list.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void profiles(void)
{
    PcList list={0};
    PcSaved saved[]={
        {"Studio.LOCAL.","Desk",false,true},
        {"192.168.10.90","Steam",true,true},
        {"192.168.10.40",NULL,false,false},
        {"studio.local","Guest",false,false},
        {"offline.local",NULL,false,false}
    };
    MdnsHost hits[]={
        {"Sunshine","studio.local",{192,168,10,40},48100},
        {"Sunshine","STUDIO.Local.",{192,168,10,41},47989},
        {"Sunshine","other.local",{192,168,10,90},47989},
    };
    pc_list_update(&list,saved,5,hits,3);
    assert(list.count==6 && list.selected==0);
    for (int i=0;i<5;i++) {
        const PcRow *r=&list.rows[i];
        assert(r->slot==i && !strcmp(r->host,saved[i].address));
        assert(r->paired==saved[i].paired && r->steam==saved[i].steam);
        if (saved[i].name) assert(!strcmp(r->name,saved[i].name));
    }
    assert(!strcmp(list.rows[0].ip,"192.168.10.41") && list.rows[0].port==47989);
    assert(!list.rows[1].ip[0] && list.rows[1].steam);
    assert(!strcmp(list.rows[2].name,"Sunshine"));
    assert(!strcmp(list.rows[2].ip,"192.168.10.40") && list.rows[2].port==48100);
    assert(!strcmp(list.rows[3].ip,list.rows[0].ip));
    assert(!list.rows[4].ip[0]);
    assert(list.rows[5].slot==-1 && !list.rows[5].steam && !list.rows[5].paired);
    list.selected=3;
    pc_list_update(&list,saved,5,NULL,0);
    assert(list.count==5 && list.selected==3 && !list.rows[3].ip[0]);
    assert(!list.rows[2].name[0]);
}

static void arrivals(void)
{
    PcList list={0};
    MdnsHost hit[]={
        {"PC","box.local.",{10,0,0,4},47989},
        {"PC","tv.local",{10,0,0,9},47989},
        {"PC","late.local",{10,0,0,2},47989},
    };
    pc_list_update(&list,NULL,0,hit,2);
    assert(list.count==2 && !strcmp(list.rows[0].host,"box.local"));
    list.selected=1;
    MdnsHost reordered[]={hit[2],hit[1],hit[0]};
    reordered[1].ip[3]=11;
    pc_list_update(&list,NULL,0,reordered,3);
    assert(list.count==3 && list.selected==1);
    assert(!strcmp(list.rows[0].host,"box.local"));
    assert(!strcmp(list.rows[1].host,"tv.local") && !strcmp(list.rows[1].ip,"10.0.0.11"));
    assert(!strcmp(list.rows[2].host,"late.local"));
    PcSaved saved[]={{"unrelated.local",NULL,false,false},{"TV.LOCAL.",NULL,false,true}};
    pc_list_update(&list,saved,2,reordered,3);
    assert(list.count==4 && list.selected==1 && list.rows[1].slot==1);
    list.selected=3;
    pc_list_update(&list,NULL,0,hit+2,1);
    assert(list.count==1 && !list.selected);
    pc_list_update(&list,NULL,0,NULL,0);
    assert(!list.selected && !list.count);
}

static void reassignment(void)
{
    PcList list={0};
    MdnsHost hosts[]={
        {"TV","tv.local",{10,0,0,11},47989},
        {"Desk","pc.local",{10,0,0,22},47989}
    };
    pc_list_update(&list,NULL,0,hosts,2);
    list.selected=1;
    hosts[0].ip[3]=22;
    hosts[1].ip[3]=11;
    pc_list_update(&list,NULL,0,hosts,2);
    assert(list.selected==1 && !strcmp(list.rows[1].host,"pc.local"));
    PcSaved saved[]={{"tv.local","TV",false,false},{"pc.local","Desk",false,false}};
    pc_list_update(&list,saved,2,hosts,2);
    PcSaved swapped[]={saved[1],saved[0]};
    pc_list_update(&list,swapped,2,NULL,0);
    assert(list.selected==0 && !strcmp(list.rows[0].host,"pc.local"));
}

static void aliases(void)
{
    MdnsHost hits[]={
        {"Shared","studio.local",{10,0,0,9},47989},
        {"Shared","alias.local",{10,0,0,2},48888},
        {"Shared","ALIAS.local.",{10,0,0,9},47989},
        {"Shared","alias.local",{10,0,0,3},47989},
        {"Shared","outside.example",{10,0,0,5},47989}
    };
    for (int i=0;i<5;i++) {
        PcList list={0};
        pc_list_update(&list,NULL,0,hits,5);
        assert(list.count==2);
        int a=strcmp(list.rows[0].ip,"10.0.0.3") ? 1 : 0;
        assert(!strcmp(list.rows[a].ip,"10.0.0.3"));
        assert(!strcmp(list.rows[a].host,"alias.local"));
        assert(!strcmp(list.rows[1-a].host,"10.0.0.5"));
        assert(list.rows[a].port==47989 && !list.rows[a].paired);
        MdnsHost tmp=hits[0]; memmove(hits,hits+1,4*sizeof *hits); hits[4]=tmp;
    }
}

static void bounds(void)
{
    PcList list={0};
    PcSaved saved[PC_SLOTS];
    MdnsHost found[MDNS_MAX_HOSTS];
    for (int i=0;i<PC_SLOTS;i++) saved[i]=(PcSaved){"host.local",NULL,false,false};
    for (int i=0;i<MDNS_MAX_HOSTS;i++) {
        found[i]=(MdnsHost){"Game","",{192,168,1,(uint8_t)(i+10)},47989};
        snprintf(found[i].host,sizeof found[i].host,"box%d.local",i);
    }
    list.selected=100;
    pc_list_update(&list,saved,100,found,100);
    assert(list.count==PC_SLOTS+MDNS_MAX_HOSTS && list.selected==list.count-1);
    list.selected=-7;
    pc_list_update(&list,saved,PC_SLOTS,found,MDNS_MAX_HOSTS);
    assert(list.selected==0);
    pc_list_update(&list,NULL,PC_SLOTS,NULL,MDNS_MAX_HOSTS);
    assert(list.count==0 && list.selected==0);
    pc_list_update(&list,saved,-1,found,-1);
    assert(!list.count);
    saved[1].address=NULL;
    pc_list_update(&list,saved,3,NULL,0);
    assert(list.count==2 && list.rows[1].slot==2);
}

int main(void)
{
    profiles();
    arrivals();
    reassignment();
    aliases();
    bounds();
    puts("PC list profile matching, network aliases, selection and bounds passed");
}
