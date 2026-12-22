// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the production menu, list and framebuffer with deterministic arrivals.
static int scans;
static bool deliver, unavailable;
static MdnsHost adverts[]={
    {"Mac mini","mini.local",{192,168,10,31},47989},
    {"Mac mini","mini.local",{192,168,10,89},47989},
    {"Living Room PC","den-pc.local",{192,168,10,42},47989},
    {"Studio","studio.local",{192,168,10,83},47989},
    {"Custom","custom.local",{192,168,10,12},49000},
};
bool bonjour_open(Bonjour *b,const IpNetwork *net,const char *target,uint32_t now)
{
    assert(!target);
    *b=(Bonjour){.started_ms=now,.active=!unavailable,.failed=unavailable};
    ++scans;
    return b->active;
}
void bonjour_close(Bonjour *b) { b->active=false; }
bool bonjour_poll(Bonjour *b,uint32_t now)
{
    if (!b->active) return false;
    if (now-b->started_ms>=2500) { b->active=false; return true; }
    if (!deliver) return false;
    deliver=false;
    b->count=COUNT(adverts);
    memcpy(b->hosts,adverts,sizeof adverts);
    return true;
}

static void computer_flows(void)
{
    menu_close();
    state=STATE_DISCONNECTED;
    CONFIGURATION old=c;
    c=(CONFIGURATION){.app=strdup("Desktop"),.auto_discover=true};
    KEY(A); assert(page==COMPUTERS && scans==1 && browser.active);
    shot("searching");
    snapshot.ms+=2500; press(0);
    assert(!browser.active && !computers.count); shot("no-computers");
    unavailable=true;
    tap_footer(VPAD_BUTTON_X); assert(browser.failed); shot("bonjour-error");
    unavailable=false;
    KEY(X); assert(browser.active && scans==3);
    deliver=true;
    KEY(A); // A arrived on an empty page. Never auto-select the first reply.
    assert(computers.count==4 && !c.address && page==COMPUTERS);
    KEY(UP); assert(computers.selected==3 && visible("Custom port"));
    KEY(A); assert(is_error && !c.address && page==COMPUTERS);
    tap(205,300); assert(computers.selected==1 && !is_error && !c.address);
    tap_footer(VPAD_BUTTON_A);
    assert(state==STATE_CONNECTING && !browser.active && unsaved && page==HOME);
    assert(c.host_count==1 && !strcmp(c.address,"den-pc.local"));
    char ip[16];
    assert(menu_take_endpoint("DEN-PC.local.",ip) && !strcmp(ip,"192.168.10.42"));
    assert(!menu_take_endpoint(c.address,ip));
    free(c.address); free(c.app); c=old;
    state=STATE_DISCONNECTED; c.auto_discover=false;
    tap(915,198); assert(page==COMPUTERS && !browser.active && scans==3);
    KEY(Y); assert(page==ADDRESS && adding_host);
    KEY(X); KEY(MINUS); tap(1150,361); tap(344,505); tap_footer(VPAD_BUTTON_R);
    assert(!strcmp(host_text,"pc.local")); KEY(R); assert(!strcmp(host_text,"pc.local"));
    shot("local-name");
    tap(27,245); assert(page==KEYBOARD && !strcmp(host_text,"pc.local"));
    KEY(A); assert(state==STATE_CONNECTING && !strcmp(c.address,"pc.local") && c.host_count==4);
    assert(!strcmp(c.hosts[2],"pc.home.arpa"));
    state=STATE_DISCONNECTED; KEY(UP); KEY(X); assert(browser.active);
    deliver=true; press(0); assert(computers.count==7);
    int wakes=wake_calls;
    tap_footer(VPAD_BUTTON_ZL); assert(wake_calls==wakes+1);
    KEY(R); assert(computers.selected==6); KEY(L); assert(computers.selected==2);
    KEY(B); assert(!browser.active && !strcmp(c.address,"pc.local"));
    free(c.address); free(c.app); c=(CONFIGURATION){.app=strdup("Desktop"),.auto_discover=true};
    assert(config_add_sunshine(&c,"mini.local"));
    assert(config_add_sunshine(&c,"office.local"));
    assert(config_select_host(&c,0));
    pair_history_record(c.address,true);
    adverts[4]=adverts[0]; // one saved PC, one sleeping, two new
    KEY(UP); deliver=true; press(0);
    assert(computers.count==4 && visible("Paired before") && visible("Living Room PC"));
    snapshot.ms+=2500; press(0);
    shot("computers");
    state=STATE_CONNECTED; s.paired=true;
    KEY(DOWN); assert(visible("Paired"));
    fail_alloc=true; KEY(A); fail_alloc=false;
    assert(is_error && page==COMPUTERS && c.host_index==0);
    tap(202,189); KEY(A);
    assert(!browser.active && !menu_take_endpoint("other.local",ip));
    assert(!menu_take_endpoint("mini.local",ip));
    state=STATE_DISCONNECTED;
    KEY(UP); deliver=true; press(0);
    snapshot.ms+=11000; KEY(A);
    assert(state==STATE_CONNECTING && !menu_take_endpoint("mini.local",ip));
    state=STATE_DISCONNECTED;
    for (int i=2;i<MAX_HOSTS;++i) {
        char h[32]; snprintf(h,sizeof h,"pc%d.local",i);
        assert(config_add_sunshine(&c,h));
    }
    memset(c.profiles.hosts[0].name,'W',63);
    c.profiles.sectioned=true;
    KEY(UP); deliver=true; press(0); KEY(DOWN);
    KEY(A); assert(page==COMPUTERS && is_error && c.host_count==MAX_HOSTS);
    KEY(LEFT); KEY(LEFT); assert(visible("Page"));
    KEY(Y); KEY(X); strcpy(host_text,"nine.local"); KEY(A);
    assert(page==HOME && !browser.active && is_error && c.host_count==MAX_HOSTS);
    KEY(R); assert(page==HOME && c.host_index==0 && visible("Computers"));
}
