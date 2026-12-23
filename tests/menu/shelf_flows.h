// SPDX-License-Identifier: GPL-3.0-or-later
static void shelf_flows(void)
{
    CONFIGURATION old=c;
    SERVER_DATA previous=s;
    bool was_dirty=unsaved;
    int calls=wake_calls,was_disabled=disable_gamepad;
    WakeResult old_wake=wake_fixture;
    uint32_t old_clock=snapshot.ms;
    menu_close();
    c=(CONFIGURATION){.app=strdup("Desktop"),.address=strdup("games.local"),
        .hosts={"games.local","den.local"},.host_count=2};
    s=(SERVER_DATA){.uuid="workstation-a",.paired=true};
    s.serverInfo.address="192.168.10.40";
    state=STATE_CONNECTED;
    disable_gamepad=0;
    notice("",false);
    press(0);
    assert(visible("Games"));
    tap(970,156);
    assert(page==GAME_SHELF && !games.count && visible("Your games go here"));
    shot("shelf-empty");
    KEY(A); KEY(B); assert(page==HOME);
    fixture=GAMES;
    KEY(X); assert(page==APPS);
    tap_footer(VPAD_BUTTON_Y);
    assert(visible("Unpin") && visible("Selected / Pinned"));
    KEY(RIGHT); KEY(Y); assert(visible("Unpin"));
    KEY(B);
    assert(!strcmp(c.app,"Desktop") && library.count==2);
    KEY(STICK_L); assert(page==GAME_SHELF && visible("Ocean Drive"));
    KEY(X); assert(games.filter==1 && games.count==2);
    KEY(X); assert(games.filter==2 && !games.count);
    tap(100,122); assert(games.filter==0 && games.count==2);
    tap(520,235); assert(games.cursor==1 && state==STATE_CONNECTED);
    KEY(Y); assert(games.count==1 && !strcmp(shelf_selection()->name,"Switch - Ocean Drive"));
    KEY(B); assert(page==HOME);
    // Learned only after a successful launch and written after teardown.
    for (int i=0;i<7;++i) {
        const char *names[]={"Bloom","Night Train","The Archive","Comet","Harbor","Café Racer","Skyline"};
        shelf_note_stream(&c,&s,200+i,names[i],false,false);
        shelf_flush();
    }
    assert(config_select_host(&c,1));
    s.uuid="workstation-b";
    shelf_note_stream(&c,&s,456,"Forest",false,false);
    shelf_flush();
    s.currentGame=456;
    KEY(STICK_L); assert(games.count==9 && visible("Resume") && visible("Forest"));
    tap_footer(VPAD_BUTTON_Y); assert(visible("Unpin"));
    shot("shelf");
    KEY(R); assert(games.cursor==6); KEY(L); assert(games.cursor==0);
    KEY(X); assert(games.filter==1 && games.count==2);
    KEY(RIGHT); assert(!strcmp(shelf_selection()->name,"Switch - Ocean Drive"));
    fail_alloc=true; KEY(A); fail_alloc=false;
    assert(page==GAME_SHELF && c.host_index==1 && !games.connecting);
    KEY(A);
    assert(c.host_index==0 && !strcmp(c.address,"games.local") && state==STATE_CONNECTING);
    state=STATE_CONNECTED;
    shelf_connect_result(&c,&s,false);
    assert(page==HOME && !games.ready && is_error && state==STATE_DISCONNECTED);
    // Saving assigns IDs to previously unnamed hosts. The old pin still
    // resolves, even on a fresh read of the shelf, and replay cannot clone it.
    c.profiles.sectioned=true;
    assert(config_save_ui(&c) && *c.profiles.hosts[c.host_index].id);
    memset(&library,0,sizeof library);
    s.uuid="workstation-a"; s.currentGame=0;
    KEY(STICK_L); KEY(X); KEY(RIGHT); KEY(A);
    state=STATE_CONNECTED;
    shelf_connect_result(&c,&s,false);
    ShelfGame pick;
    assert(page==HOME && state==STATE_START_STREAM && shelf_take(&pick) && !shelf_take(&pick));
    assert(pick.id==701 && pick.is_switch && !pick.motion && !strcmp(c.app,"Desktop"));
    assert(shelf_verify(NULL,&s,&c,&pick));
    shelf_note_stream(&c,&s,pick.id,pick.name,pick.is_switch,pick.motion);
    shelf_flush();
    assert(library.count==9 && library.rows[0].pinned && library.rows[0].played);
    assert(!strcmp(library.rows[0].profile,c.profiles.hosts[c.host_index].id));
    disable_gamepad=1;
    assert(!shelf_verify(NULL,&s,&c,&pick));
    disable_gamepad=0;
    state=STATE_DISCONNECTED;
    KEY(STICK_L);
    wake_fixture=WAKE_UNKNOWN; KEY(ZL);
    assert(!games.waiting && state==STATE_DISCONNECTED);
    wake_fixture=WAKE_SENT;
    snapshot.ms=UINT32_MAX-100;
    tap_footer(VPAD_BUTTON_ZL);
    assert(games.waiting && visible("Cancel"));
    shot("shelf-waking");
    KEY(A); KEY(B);
    assert(page==GAME_SHELF && !games.waiting && !games.connecting);
    snapshot.ms+=4500; press(0); assert(state==STATE_DISCONNECTED);
    KEY(ZL);
    for (int i=0;i<3;++i) {
        snapshot.ms+=3999; press(0); assert(state==STATE_DISCONNECTED && games.waiting);
        snapshot.ms++; press(0); assert(state==STATE_CONNECTING && games.connecting);
        state=STATE_DISCONNECTED; shelf_connect_result(&c,&s,false);
    }
    press(0);
    assert(!games.waiting && !games.connecting && wake_calls==calls+3);
    KEY(A); state=STATE_DISCONNECTED; shelf_connect_result(&c,&s,true);
    assert(!games.waiting && !games.connecting);
    tap(822,126); assert(games.forget);
    KEY(A); KEY(RIGHT); assert(games.forget && games.count==9);
    KEY(B); assert(!games.forget && games.count==9);
    KEY(MINUS); tap_footer(VPAD_BUTTON_X); assert(!games.forget && games.count==8);
    KEY(B); menu_close();
    free(c.address); free(c.app); c=old; s=previous;
    disable_gamepad=was_disabled; snapshot.ms=old_clock;
    unsaved=was_dirty; fixture=NORMAL; wake_calls=calls; wake_fixture=old_wake;
    notice("",false);
}
