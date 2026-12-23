// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shelf.h"

// Included once by menu.c. The existing session loop owns all network I/O.
// Filtering and drawing use only local data. A tap never initiates a session.
static struct {
    int filter,order[SHELF_LIMIT],count,cursor,art_page;
    int attempts;
    uint32_t since;
    bool waiting,connecting,ready,forget,bind_played;
    ShelfGame chosen,played;
    const char *hint;
} games;

// A new computer can be pinned before its first save assigns a profile ID.
// Only an unambiguous Sunshine address can inherit such an unscoped card.
static bool shelf_can_bind(const CONFIGURATION *c,const ShelfGame *game)
{
    if (!*game->profile) return false;
    ShelfGame old=*game;
    *old.profile=0;
    return shelf_slot(c,&old)==c->host_index;
}

static int shelf_live_card(const ShelfGame *game,bool can_bind,bool update)
{
    int at=shelf_find(game);
    if (at>=0 || !can_bind) return at;
    ShelfGame old=*game;
    *old.profile=0;
    at=shelf_find(&old);
    if (at>=0 && update) {
        strcpy(library.rows[at].profile,game->profile);
        library.changed=true;
    }
    return at;
}

static bool shelf_pinned(const CONFIGURATION *c,const SERVER_DATA *s,PAPP_LIST app)
{
    ShelfGame game;
    if (!app || !shelf_make(&game,c,s,app->id,app->name,switch_entry(app),false)) return false;
    shelf_load();
    int at=shelf_live_card(&game,shelf_can_bind(c,&game),false);
    return at>=0 && library.rows[at].pinned;
}

static const char *shelf_pin(ShelfGame g)
{
    shelf_load();
    if (!shelf_update(g,true)) return "12 pins in use. Unpin another game first.";
    if (!shelf_store()) return "Change kept in memory only. Check SD card space and the lock tab.";
    int at=shelf_find(&g);
    return at>=0 && library.rows[at].pinned ? (page==GAME_SHELF ? "Added to pinned games." :
        "Pinned. Press the left stick on Home to open Games.") :
                                               "Removed from pinned games.";
}

static void shelf_pin_app(PCONFIGURATION c,PSERVER_DATA s,PAPP_LIST app)
{
    ShelfGame game;
    if (!app || !shelf_make(&game,c,s,app->id,app->name,switch_entry(app),c->dsu_motion)) {
        shelf_pin_hint="Cannot pin this app. Check the profile, pairing and app name.";
        return;
    }
    shelf_load();
    shelf_live_card(&game,shelf_can_bind(c,&game),true);
    shelf_pin_hint=shelf_pin(game);
}

void shelf_note_stream(const CONFIGURATION *c,const SERVER_DATA *s,int id,
                       const char *name,bool is_switch,bool motion)
{
    // Do not open the SD or stall the stream. Commit only after teardown.
    // Generic Resume does not know the app name and must not invent one.
    games.played=(ShelfGame){0};
    ShelfGame game;
    if (shelf_make(&game,c,s,id,name,is_switch,motion)) {
        games.played=game;
        games.bind_played=shelf_can_bind(c,&game);
    }
}

void shelf_flush(void)
{
    if (!games.played.id) return;
    shelf_load();
    shelf_live_card(&games.played,games.bind_played,true);
    shelf_update(games.played,false);
    games.played=(ShelfGame){0};
    shelf_store();
}

static ShelfGame *shelf_selection(void)
{
    if (games.cursor<0 || games.cursor>=games.count) return NULL;
    return &library.rows[games.order[games.cursor]];
}

static void shelf_filter(int filter,int cursor)
{
    games.filter=filter;
    games.count=0;
    for (int i=0;i<library.count;++i) {
        const ShelfGame *g=&library.rows[i];
        if ((filter==1 && !g->pinned) || (filter==2 && !g->played)) continue;
        games.order[games.count++]=i;
    }
    games.cursor=cursor<games.count ? cursor : games.count ? games.count-1 : 0;
    games.art_page=-1;
    dirty=true;
}

static void shelf_open(void)
{
    menu_close();
    shelf_load();
    games.hint=NULL;
    games.connecting=games.ready=games.waiting=games.forget=false;
    page=GAME_SHELF;
    shelf_filter(0,0);
}

static void shelf_cancel(void)
{
    games.waiting=games.connecting=games.ready=false;
    games.attempts=0;
    games.hint="Canceled. No app was started.";
    dirty=true;
}

static void shelf_begin(PCONFIGURATION c,bool wake)
{
    ShelfGame *g=shelf_selection();
    if (!g) return;
    int slot=shelf_slot(c,g);
    if (slot<0) {
        games.hint="Host is missing or ambiguous. Open Computers, then pin the app again.";
        return;
    }
    if (wake) {
        WakeResult rc=wake_send(c->hosts[slot]);
        if (rc!=WAKE_SENT) {
            games.hint=rc==WAKE_UNKNOWN ? "Connect to this host once to learn its wake address." :
                                          "Could not send Wake. Check the local network.";
            return;
        }
    }
    if (slot!=c->host_index || !host_same(c->address,g->host)) {
        if (!config_select_host(c,slot)) {
            games.hint="Cannot load the host profile.";
            return;
        }
        unsaved=true;
    }
    *picked_ip=*picked_name=0;
    games.chosen=*g;
    games.attempts=wake ? 3 : 1;
    games.waiting=wake;
    games.connecting=!wake;
    games.ready=false;
    games.since=ip_platform_input().ms;
    games.hint=NULL;
    state=wake ? STATE_DISCONNECTED : STATE_CONNECTING;
}

static void shelf_poll(void)
{
    if (page!=GAME_SHELF || !games.waiting) return;
    if ((uint32_t)(ip_platform_input().ms-games.since)<4000) return;
    games.waiting=false;
    games.connecting=true;
    dirty=true;
    state=STATE_CONNECTING;
}

void shelf_connect_result(PCONFIGURATION c,PSERVER_DATA server,bool cancelled)
{
    if (!games.connecting) return;
    games.connecting=false;
    dirty=true;
    if (cancelled) { shelf_cancel(); return; }
    if (state!=STATE_CONNECTED) {
        if (--games.attempts>0) {
            games.since=ip_platform_input().ms;
            games.waiting=true;
            return;
        }
        games.hint="No reply. Check Sunshine, or use ZL to wake a sleeping PC and retry.";
        return;
    }
    if (!server->paired || !server->uuid || strcmp(server->uuid,games.chosen.uuid) ||
        shelf_slot(c,&games.chosen)!=c->host_index || !host_same(c->address,games.chosen.host)) {
        state=STATE_DISCONNECTED;
        menu_close();
        notice("Host changed or is no longer paired. Check Computers and pin the game again.",true);
        return;
    }
    games.ready=true;
    menu_close();
    state=STATE_START_STREAM;
}

bool shelf_take(ShelfGame *out)
{
    if (!games.ready) return false;
    games.ready=false;
    *out=games.chosen;
    return true;
}

bool shelf_verify(GS_CLIENT client,PSERVER_DATA s,PCONFIGURATION c,const ShelfGame *g)
{
    const char *error=NULL;
    if (!s->paired || !s->uuid || strcmp(s->uuid,g->uuid) ||
        shelf_slot(c,g)!=c->host_index || !host_same(c->address,g->host))
        error="Host changed. Check Computers and pin this game again.";
    else if (s->currentGame && s->currentGame!=g->id)
        error="Another app is active. Resume it on Home or close it on the computer.";
    else {
        PAPP_LIST list=NULL;
        int matches=0;
        bool same=false;
        if (gs_applist(client,s,&list)==GS_OK) {
            for (PAPP_LIST p=list;p;p=p->next) {
                if (p->id!=g->id) continue;
                ++matches;
                same=p->name && !strcmp(g->name,p->name);
                if (g->is_switch) error=switch_blocked(c,s,p);
            }
        }
        menu_free_apps(list);
        if (!same || matches!=1) error="App changed or unavailable. Press X on Home and pin it again.";
    }
    if (error) {
        state=STATE_CONNECTED;
        notice(error,true);
    }
    return !error;
}

static UiRect shelf_tab(int i) { return ui_rect(64+224*i,106,210,48); }

static void shelf_tap(int x,int y)
{
    if (games.waiting || games.forget) return;
    if (games.count && ui_hit(ui_rect(733,106,210,48),x,y)) {
        games.forget=true;
        dirty=true;
        return;
    }
    for (int i=0;i<3;++i) {
        if (ui_hit(shelf_tab(i),x,y)) { games.hint=NULL; shelf_filter(i,0); return; }
    }
    for (int i=0;i<SHELF_PAGE;++i) {
        int at=games.cursor/SHELF_PAGE*SHELF_PAGE+i;
        if (at<games.count && ui_hit(switch_tile(i),x,y)) {
            games.cursor=at;
            games.hint=NULL;
            dirty=true;
            return;
        }
    }
}

static void shelf_input(PCONFIGURATION c,uint32_t buttons)
{
    games.hint=NULL;
    if (games.forget) {
        if (buttons&VPAD_BUTTON_B) games.forget=false;
        else if (buttons&VPAD_BUTTON_X) {
            games.forget=false;
            shelf_remove(games.order[games.cursor]);
            games.hint=shelf_store() ? "Removed from Games. The host app is untouched." :
                                       "Removed from memory only. Check SD card space and the lock tab.";
            shelf_filter(games.filter,games.cursor);
        }
        return;
    }
    if (buttons&VPAD_BUTTON_B) {
        if (games.waiting) shelf_cancel();
        else menu_close();
        return;
    }
    if (games.waiting) return;
    if (buttons&VPAD_BUTTON_X) { shelf_filter((games.filter+1)%3,0); return; }
    ShelfGame *g=shelf_selection();
    if (!g) return;
    if (buttons&VPAD_BUTTON_MINUS) games.forget=true;
    else if (buttons&VPAD_BUTTON_Y) {
        games.hint=shelf_pin(*g);
        shelf_filter(games.filter,games.cursor);
    } else if (buttons&(VPAD_BUTTON_A|VPAD_BUTTON_ZL)) {
        shelf_begin(c,(buttons&VPAD_BUTTON_ZL)!=0);
    } else {
        // Use the same six-tile navigation as the host and Switch grids.
        app_count=games.count;
        app_index=games.cursor;
        move_app(buttons);
        games.cursor=app_index;
    }
}

static void shelf_artwork(void)
{
    int first=games.cursor/SHELF_PAGE*SHELF_PAGE;
    if (games.art_page==first) return;
    games.art_page=first;
    struct APP_LIST ids[SHELF_PAGE]={0};
    for (int i=0;i<SHELF_PAGE && first+i<games.count;++i) {
        ids[i].id=library.rows[games.order[first+i]].id;
        if (i) ids[i-1].next=&ids[i];
    }
    artwork_load_page(games.count ? ids : NULL,0);
}

static const char *shelf_title(const ShelfGame *g)
{
    return g->name+(g->is_switch ? 9 : 0);
}

static void shelf_draw(PCONFIGURATION c,const SERVER_DATA *s)
{
    header("Games");
    const char *tabs[]={"All games","Pinned","Recent"};
    for (int i=0;i<3;++i)
        ui_button(shelf_tab(i),i==games.filter ? UI_SELECTED : UI_NORMAL,23,tr(tabs[i]));
    ShelfGame *active=shelf_selection();
    if (!active) {
        ui_face(ui_rect(63,195,1154,265),30,UI_NORMAL);
        centered(95,285,37,1090,TAG,games.filter==1 ? "No pinned games" :
                 games.filter==2 ? "No recent games" : "Your games go here");
        centered(95,356,28,1090,INK,"Connect to Sunshine. On Home press X, then Y to pin an app.");
        centered(95,408,25,1090,MUTED,"Games you play also appear here after disconnecting.");
        if (games.hint) pc_text(65,548,25,1140,TAG,tr(games.hint));
        const struct key_hint keys[]={{"X","Filter"},{"B","Back"}};
        footer(keys,COUNT(keys));
        return;
    }
    if (!games.waiting && !games.forget)
        menu_action(ui_rect(733,106,210,48),UI_NORMAL,22,"-","Remove");
    label(985,140,24,230,MUTED,ui_prefs.ru ? "Игра %d из %d" : "Game %d of %d",games.cursor+1,games.count);
    shelf_artwork();
    bool resume=false;
    for (int i=0;i<SHELF_PAGE;++i) {
        int at=games.art_page+i;
        if (at>=games.count) break;
        ShelfGame *g=&library.rows[games.order[at]];
        int slot=shelf_slot(c,g);
        bool paired=slot>=0 && slot==c->host_index && state==STATE_CONNECTED &&
                    s->paired && s->uuid && !strcmp(g->uuid,s->uuid);
        bool running=paired && g->id==s->currentGame;
        if (active==g) resume=running;
        UiRect r=switch_tile(i);
        ui_face(r,24,g==active ? UI_SELECTED : UI_NORMAL);
        int x=r.x+18,y=r.y+31;
        const uint8_t *art=artwork_get(i);
        const char *name=shelf_title(g);
        if (art) Font_Image(x,y,84,84,art);
        else {
            static const unsigned tint[]={0x167F94,0x5961AD,0x147D62,0xAB4763,0x996028,0x3972AF};
            unsigned shade=tint[g->id%6];
            ui_gradient(ui_rect(x,y,84,84),16,ui_mix(shade,UI_WHITE,42),shade);
            char first[5]={0};
            size_t n=1;
            while (n<4 && (name[n]&0xc0)==0x80) ++n;
            memcpy(first,name,n);
            ui_center(ui_rect(x+6,y+4,72,76),38,UI_WHITE,first);
        }
        const char *host=g->profile[0] ? g->profile : g->host;
        if (slot>=0 && c->profiles.sectioned && c->profiles.hosts[slot].name[0])
            host=c->profiles.hosts[slot].name;
        pc_text(r.x+118,r.y+47,25,237,g==active ? TAG : INK,name);
        pc_text(r.x+118,r.y+83,22,237,MUTED,host);
        const char *status=slot<0 ? "Missing host" : running ? "Running" : paired ? "Paired" :
                           g->is_switch ? "Switch" : g->played ? "Recent" : "Saved";
        label(r.x+118,r.y+117,20,238,slot<0 ? WARNING : TAG,"%s%s",g->pinned ? tr("Pinned  /  ") : "",tr(status));
    }
    pc_text(65,536,30,1140,INK,active->name);
    if (games.forget) {
        pc_text(65,583,24,1144,WARNING,tr("Remove this game from the shelf and history? The host app will stay installed."));
        const struct key_hint keys[]={{"B","Cancel"},{"X","Remove"}};
        footer(keys,COUNT(keys));
        return;
    }
    const char *note=games.waiting ? "Wake sent. Waiting for the computer. Press B to cancel." :
                     games.hint ? games.hint :
                     library.changed ? "SD unavailable. Game history is in memory only." :
                     active->is_switch ? (active->motion ? "Switch game with DSU and motion." : "Switch game with DSU.") :
                     "Checks the saved computer and app before starting. ZL sends Wake first.";
    pc_text(65,583,24,1144,MUTED,tr(note));
    if (games.waiting) {
        const struct key_hint keys[]={{"B","Cancel"}};
        footer(keys,COUNT(keys));
    } else {
        const struct key_hint keys[]={{"L/R","Page"},{"X","Filter"},{"Y",active->pinned ? "Unpin" : "Pin"},
                                      {"ZL","Wake + play"},{"B","Back"},{"A",resume ? "Resume" : "Play"}};
        footer(keys,COUNT(keys));
    }
}
