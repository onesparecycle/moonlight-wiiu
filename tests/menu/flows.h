static void font_boundaries(void) {
    // All four sides of the pitch-padded surface, with and without a lock.
    Font_Box(0,0,1,1,0,0);
    Font_Label(0,0,30,10,INK,"x");
    fail_lock=true;
    Font_BeginCanvas(); Font_EndCanvas();
    fail_lock=false;
    Font_BeginCanvas();
    Font_Box(-3,-4,8,7,9,TAG);
    Font_Box(1279,719,8,2,2,INK);
    Font_Box(-20,1,1,1,0,0);
    Font_Box(0,1,0,1,0,0);
    Font_Box(1,1,1,0,0,0);
    assert(pixels[0][0][3]==255 && pixels[0][5][3]==0 && pixels[719][1280][3]==0);
    Font_Label(-4,5,30,100,INK,"A");
    Font_Label(1272,730,30,100,INK,"B");
    Font_Label(0,100,30,1,INK,"too long");
    Font_Label(0,100,30,100,INK,NULL);
    Font_Label(0,100,0,100,INK,"");
    Font_Label(0,100,30,0,INK,"");
    assert(!Font_Fit(18,0,"text") && !Font_Fit(0,100,"text") && !Font_TextWidth(18,NULL));
    const char *utf8="é€😀";
    int width=Font_TextWidth(28,utf8);
    assert(width>0 && Font_Fit(28,width,utf8)==9 && Font_Fit(28,width-1,utf8)==5);
    const char *bad[]={"\x80","\xf5","\xc2","\xed\xa0\x80","\xf4\x90\x80\x80"};
    for (int i=0;i<COUNT(bad);i++) {
        const char *p=bad[i];
        assert(read_char(&p)=='?' && p>bad[i]);
    }
    const char *tab="\t";
    assert(read_char(&tab)==' ');
    Font_EndCanvas();
}

static void first_run(void) {
    int writes=locks, presented=tv;
    press(0);
    assert(locks==writes && tv==presented+1); // No redraw while idle.
    KEY(B); KEY(R); assert(page==HOME && state==STATE_DISCONNECTED);
    KEY(X); assert(page==HOME && !apps);
    KEY(ZR); assert(state==STATE_DISCONNECTED && !visible("ZR"));
    KEY(MINUS); assert(is_error && !c.address);
    KEY(Y); assert(page==ADDRESS && editor.wheel.cursor==3);
    KEY(RIGHT); assert(editor.wheel.cursor==0);
    KEY(LEFT); assert(editor.wheel.cursor==3);
    for (int i=0;i<10;i++) KEY(L);
    assert(editor.wheel.octet[3]==0);
    KEY(DOWN); assert(editor.wheel.octet[3]==255);
    KEY(UP); assert(editor.wheel.octet[3]==0);
    KEY(B); assert(page==HOME && !c.address && !unsaved);
    KEY(Y); fail_alloc=true; KEY(A); fail_alloc=false;
    assert(is_error && !c.address && state==STATE_DISCONNECTED);
    c.address=strdup("");
    KEY(MINUS); assert(is_error);
    KEY(ZR); assert(state==STATE_DISCONNECTED);
    KEY(Y); KEY(X); assert(page==KEYBOARD);
    KEY(RIGHT); KEY(X); assert(!strcmp(host_text,"w"));
    KEY(DOWN); KEY(LEFT); KEY(X); assert(!strcmp(host_text,"wa"));
    KEY(Y); assert(!strcmp(host_text,"w"));
    KEY(MINUS); assert(!*host_text);
    KEY(B); assert(page==ADDRESS);
    KEY(B); free(c.address);
    c.address=strdup("999.0.-1.8");
    KEY(Y); assert(editor.wheel.octet[0]==192 && editor.wheel.octet[2]==1); KEY(B);
    free(c.address); c.address=NULL;
}

static void settings(void) {
    CONFIGURATION initial=c;
    KEY(PLUS); KEY(ZR);
    assert(draft.stream.width==1280 && draft.stream.height==720 && draft.stream.fps==60 && draft.stream.bitrate==7000 && !draft.gamepad_only);
    shot("home-tv");
    KEY(ZL);
    assert(draft.stream.width==854 && draft.stream.height==480 && draft.stream.fps==60 && draft.stream.bitrate==3500 && draft.gamepad_only);
    shot("home-gamepad");
    KEY(B); assert(!memcmp(&c,&initial,sizeof c));
    KEY(PLUS); KEY(X); assert(page==LAB); KEY(X); assert(page==OPTIONS && row==0);
    KEY(L); assert(row==12);
    KEY(R); KEY(UP); assert(row==17); KEY(DOWN);
    for (int n=0;n<COUNT(options);n++) {
        assert(row==n);
        struct option *o=&options[n];
        int start=*o->value;
        for (int i=0;i<o->count;i++) {
            int old=*o->value;
            KEY(RIGHT);
            assert(*o->value!=old);
            if (!n) {
                int j=0;
                while (j<COUNT(widths) && widths[j]!=draft.stream.width) j++;
                assert(j<COUNT(widths) && draft.stream.height==heights[j]);
            }
        }
        assert(*o->value==start);
        for (int i=0;i<o->count;i++) KEY(LEFT);
        assert(*o->value==start);
        KEY(LEFT); KEY(DOWN);
    }
    KEY(B);
    assert(page==HOME && !memcmp(&initial,&c,sizeof c));
    assert(swap_buttons && autostream && mouse_mode==MOUSE_MODE_ABSOLUTE && !unsaved);
}

static void applications(void) {
    for (fixture=EMPTY;fixture<=OFFLINE;fixture++) {
        KEY(X); assert(is_error && page==HOME && !apps);
    }
    shot("apps-unavailable");
    fixture=MANY;
    KEY(X); assert(app_count==8 && app_index==0);
    shot("apps-list");
    KEY(LEFT); assert(app_index==7);
    KEY(RIGHT); assert(!app_index);
    KEY(DOWN); assert(app_index==3);
    KEY(RIGHT); assert(app_index==4);
    KEY(UP); assert(app_index==1);
    KEY(LEFT); assert(!app_index);
    KEY(R); assert(app_index==6);
    KEY(R); assert(app_index==7); shot("apps-last");
    KEY(L); assert(app_index==1);
    KEY(L); assert(app_index==0);
    KEY(B); assert(page==HOME && !apps && !strcmp(c.app,"Test & Games"));
    KEY(X); KEY(X); assert(page==APPS);
    KEY(DOWN); fail_alloc=true; KEY(A); fail_alloc=false;
    assert(is_error && !apps && !strcmp(c.app,"Test & Games"));
    for (fixture=UNTITLED;fixture<=LONG_TITLE;fixture++) {
        allow_long=true;
        KEY(X); assert(page==APPS);
        KEY(A); assert(page==HOME && is_error && !apps && !strcmp(c.app,"Test & Games"));
        allow_long=false;
    }
    fixture=NORMAL;
}

static void hosts(void) {
    assert(state==STATE_CONNECTED);
    KEY(B); assert(state==STATE_DISCONNECTED);
    KEY(A); assert(state==STATE_CONNECTING);
    state=STATE_CONNECTED;
    KEY(A); assert(state==STATE_START_STREAM);
    state=STATE_CONNECTED;
    KEY(ZR); assert(state==STATE_START_STEAM);
    state=STATE_CONNECTED;
    c.host_count=2;
    strcpy(c.hosts[1],"sunshine.local");
    fail_alloc=true; KEY(R); fail_alloc=false;
    assert(is_error && !c.host_index && state==STATE_CONNECTED);
    assert(visible("Apps") && visible("Host") && visible("Disconnect"));
    c.stream.width=1920; c.stream.height=1080; c.stream.bitrate=50000;
    c.warnings=1;
    notice("Connection lost.\nMake sure Sunshine is running and both devices are connected to the same network.",true);
    press(0); shot("multi-host");
    c.warnings=0;
    KEY(L);
    assert(c.host_index==1 && state==STATE_DISCONNECTED && !strcmp(c.address,"sunshine.local"));
    shot("hosts");
    KEY(Y); assert(editor.wheel.octet[3]==100); KEY(B); assert(!strcmp(c.address,"sunshine.local"));
    KEY(R); assert(!c.host_index && !strcmp(c.address,"192.168.1.111"));
    KEY(Y); assert(editor.wheel.octet[3]==111); KEY(DOWN); KEY(A);
    assert(state==STATE_CONNECTING && !strcmp(c.hosts[0],"192.168.1.110") && c.host_count==2);
    state=STATE_DISCONNECTED;
    assert(!rename("testconf","missing"));
    KEY(MINUS); assert(is_error && unsaved); shot("save-error");
    assert(!rename("missing","testconf"));
    KEY(MINUS); assert(!is_error && !unsaved);
    c.warnings=2; c.logs=1; KEY(X); shot("warnings");
    c.logs=0; KEY(X);
    allow_long=true;
    free(c.app); c.app=memset(calloc(256,1),'W',255);
    KEY(X); shot("long-title");
    allow_long=false;
    free(c.app); c.app=strdup("Desktop");
}

// Exercise the adaptive footer at a higher text density than the English
// menu, so a change in font metrics cannot silently push actions offscreen.
static void dense_footer(void) {
    const struct key_hint keys[]={
        {"X","Applications"}, {"Y","Address"}, {"L/R","Host"},
        {"+","Settings"}, {"-","Save profile"}, {"B","Disconnect"}
    };
    header("Settings");
    footer(keys,COUNT(keys));
    assert(visible("Applications") && visible("Disconnect"));
}

// Exercise coordinates against the same frames and hit targets drawn on screen.
static void touch_flows(void) {
    state=STATE_DISCONNECTED; menu_close(); press(0);
    wake_fixture=WAKE_UNKNOWN; int wakes=wake_calls;
    tap(1030,320); assert(wake_calls==wakes+1 && is_error);
    wake_fixture=WAKE_SENT; KEY(ZL); assert(wake_calls==wakes+2 && !is_error);
    wake_fixture=WAKE_SEND_FAILED; KEY(ZL); assert(is_error);

    VPADTouchData point={.x=110,.y=300,.touched=1,.validity=VPAD_VALID};
    menu_touch_sample(&point); menu_touch_begin_poll(); press(0);
    assert(state==STATE_DISCONNECTED); // A tap from another polling context is discarded.
    VPADTouchData reset={0}; menu_touch_sample(&reset);
    point.validity=1;
    menu_touch_sample(&point); press(0); assert(state==STATE_DISCONNECTED);
    point.validity=VPAD_VALID; menu_touch_sample(&point); press(0);
    assert(state==STATE_CONNECTING);
    state=STATE_DISCONNECTED; menu_touch_sample(&point); press(0);
    assert(state==STATE_DISCONNECTED); // A held contact never repeats.
    VPADTouchData release={0}; menu_touch_sample(&release);

    tap(110, 300); assert(state==STATE_CONNECTING);
    state=STATE_DISCONNECTED; press(0);
    tap(1250, 700); assert(page==HOME && state==STATE_DISCONNECTED);
    tap(100, 650); /* first footer entry opens address on disconnected home */
    assert(page==ADDRESS);
    tap(100, 300); assert(editor.wheel.cursor==0);
    tap(100, 198); assert(editor.wheel.octet[0]==193);
    tap(100, 198); assert(editor.wheel.octet[0]==194);
    tap(100, 382); assert(editor.wheel.octet[0]==193);
    tap(364, 659); assert(page==KEYBOARD);
    shot("keyboard");
    tap(1150, 145); /* clear */
    strcpy(host_text, "bad..name"); tap_footer(VPAD_BUTTON_A);
    assert(page==KEYBOARD && is_error && state==STATE_DISCONNECTED);
    tap(1150, 145);
    tap_footer(VPAD_BUTTON_A); assert(page==KEYBOARD && is_error && state==STATE_DISCONNECTED);
    tap(1150, 500); assert(!*host_text); /* delete on empty */
    tap(100, 365); /* q */
    tap(100, 435); /* a */
    tap(100, 510); /* z */
    tap(920, 510); /* dot */
    tap(100, 365); /* q */
    assert(!strcmp(host_text,"qaz.q"));
    tap(100, 650); assert(state==STATE_CONNECTING && !strcmp(c.address,"qaz.q"));
    state=STATE_CONNECTED; s.paired=true; press(0);
    tap(290,650); /* Address footer */
    assert(page==ADDRESS); KEY(B);
    KEY(PLUS); tap(100, 200); assert(row==1);
    tap(1248,650); assert(page==OPTIONS && row==1);
    tap_footer(VPAD_BUTTON_R); assert(row==7);
    for (int i=0; i<footer_count; ++i) if (footer_targets[i].button==VPAD_BUTTON_R) {
        tap(footer_targets[i].x+1,650);
        break;
    }
    assert(row==1);
    int old=draft.stream.fps; tap(1170, 200); assert(draft.stream.fps!=old);
    tap(10,10); assert(page==OPTIONS); KEY(B);
    fixture=MANY; KEY(X); tap(500,200); assert(app_index==1); tap_footer(VPAD_BUTTON_A);
    assert(page==HOME && !strcmp(c.app,"Café Racer")); fixture=NORMAL;
}

static void artwork_flows(void) {
    static const unsigned char red_png[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,6,0,0,0,31,21,196,137,0,0,0,13,73,68,65,84,120,156,99,248,207,192,240,31,0,5,0,1,255,137,153,61,29,0,0,0,0,73,69,78,68,174,66,96,130};
    static const unsigned char oversized_png[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,4,1,0,0,0,1,8,6,0,0,0,175,204,183,11,0,0,0,29,73,68,65,84,120,156,237,195,1,9,0,0,12,4,161,235,95,250,215,99,40,216,106,170,170,170,234,255,7,175,137,250,104,84,142,131,170,0,0,0,0,73,69,78,68,174,66,96,130};
    assert(!mkdir("testconf/artwork", 0700));
    FILE *big=fopen("testconf/artwork/789.png", "wb"); assert(big);
    assert(fwrite(oversized_png,1,sizeof oversized_png,big)==sizeof oversized_png); fclose(big);
    APP_LIST too_large={.id=789}; artwork_load_page(&too_large,0);
    assert(!artwork_get(0)); assert(!remove("testconf/artwork/789.png"));
    FILE *f=fopen("testconf/artwork/456.png", "wb"); assert(f);
    assert(fwrite(red_png,1,sizeof red_png,f)==sizeof red_png); fclose(f);
    f=fopen("testconf/artwork/123.png", "wb"); assert(f); fputs("bad png",f); fclose(f);
    state=STATE_CONNECTED; s.paired=true; s.currentGame=0; fixture=NORMAL;
    KEY(X); assert(page==APPS);
    assert(pixels[150][100][0]==255 && pixels[150][100][1]==0 && pixels[150][100][2]==0);
    assert(!remove("testconf/artwork/456.png"));
    KEY(DOWN); assert(pixels[150][100][0]==255); // Cache is not reloaded by redraw.
    assert(pixels[150][490][0]!=255); // Invalid image falls back.
    KEY(B); KEY(X); assert(pixels[150][100][0]!=255); // Reopen reloads.
    KEY(B); assert(!remove("testconf/artwork/123.png"));
}
// End-to-end input through the real menu and drawing pipeline. The platform
// supplies the local interface and one controller sample per menu update.
static void address_flows(void) {
    CONFIGURATION original=c;
    mock_net=(IpNetwork){{10,42,7,23},{255,255,255,0}};
    c.host_count=3;
    strcpy(c.hosts[0],"10.42.7.65");
    strcpy(c.hosts[1],"192.168.1.40");
    strcpy(c.hosts[2],"pc.home.arpa");
    KEY(Y); assert(page==ADDRESS && visible("Saved LAN"));
    assert(!memcmp(editor.wheel.octet,(uint8_t[]){10,42,7,100},4));
    assert(editor.prefilled && !editor.edited);
    shot("ip-wheels");
    int idle=locks;
    press(0); assert(locks==idle);
    KEY(Y); assert(editor.wheel.octet[3]==65 && !c.address);
    KEY(PLUS); assert(editor.mode==IP_DIGITS);
    tap(697,287); tap(885,285);
    assert(editor.number==45);
    shot("ip-keypad");
    KEY(L); tap(697,187); KEY(R);
    KEY(B); assert(!memcmp(editor.wheel.octet,(uint8_t[]){10,42,7,65},4));
    tap(175,484); assert(editor.wheel.octet[3]==65);
    tap(1087,275); assert(editor.dragging);
    snapshot=(IpPlatformInput){.fresh=true,.touch_fresh=true,.touched=true,.valid=true,.y=299};
    press(0); assert(editor.wheel.octet[3]==67);
    snapshot.touched=false; press(0); assert(!editor.dragging);
    snapshot=(IpPlatformInput){.fresh=true,.ms=100};
    press(0);
    snapshot.ms=116; snapshot.stick_y=1; press(0);
    snapshot.ms=136; press(0); assert(editor.wheel.octet[3]==71);
    snapshot.stick_y=0; snapshot.ms=151; press(0);
    snapshot.hold=VPAD_BUTTON_ZR; KEY(ZR);
    assert(editor.wheel.octet[3]==72);
    for (int i=0;i<5;i++) { snapshot.ms+=100; press(0); }
    assert(editor.wheel.octet[3]>72);
    snapshot=(IpPlatformInput){.fresh=true};
    KEY(B); assert(page==HOME && !c.address);
    KEY(Y); KEY(X);
    tap(1150,361);
    assert(!strcmp(host_text,"p") && visible("pc.home.arpa"));
    shot("ip-lookup");
    tap(168,215);
    assert(!strcmp(host_text,"pc.home.arpa") && !c.address);
    KEY(MINUS); KEY(PLUS);
    assert(!strcmp(host_text,"pc.home.arpa") && !c.address);
    strcpy(host_text,"10.42.7.23"); KEY(A);
    assert(page==ADDRESS && visible("Unavailable") && !c.address);
    shot("ip-self");
    KEY(X); strcpy(host_text,"8.8.8.8"); KEY(A);
    assert(editor.mode==IP_CONFIRM && !c.address && state==STATE_DISCONNECTED);
    shot("ip-wan");
    KEY(B); KEY(B); assert(!c.address);
    // Inspect maximum-width glyphs at every pixel offset of a moving wheel.
    const char *peers[]={"192.168.212.254","192.168.255.250","192.168.200.200","192.168.220.233"};
    IpEditor check;
    ip_editor_open(&check,"192.168.255.255",NULL,peers,4);
    for (int i=-42;i<=42;i++) {
        check.wheel.offset=(float)i/84;
        ip_editor_draw(&check);
    }
    ip_editor_update(&check,&(IpInput){.digits=true});
    for (int i=0;i<12;i++) {
        check.key=i;
        check.invalid=(i%2)!=0;
        ip_editor_draw(&check);
    }
    c=original; mock_net=(IpNetwork){0};
    dirty=true; press(0);
}

static void saved_profile_flow(void)
{
    // A LAN hint can point at a different protocol. It must select the
    // configured profile and preserve all stored addresses, even after save.
    menu_close();
    state=STATE_DISCONNECTED;
    c.host_count=3;
    c.host_index=0;
    c.profiles.sectioned=true;
    free(c.address);
    c.address=strdup("192.168.10.31");
    strcpy(c.hosts[0],c.address);
    strcpy(c.hosts[1],"192.168.10.40");
    strcpy(c.hosts[2],"pc.home.arpa");
    const char *ids[]={"work","play","lab"};
    for (int i=0;i<3;i++) strcpy(c.profiles.hosts[i].id,ids[i]);
    c.profiles.hosts[0].protocol=HOST_SUNSHINE;
    c.profiles.hosts[1].protocol=HOST_STEAM;
    c.profiles.hosts[2].protocol=HOST_SUNSHINE;
    strcpy(c.profiles.hosts[2].app,"Lab desktop");
    mock_net=(IpNetwork){{192,168,10,100},{255,255,255,0}};
    KEY(Y); assert(editor.hints[0].source==IP_SAVED);
    KEY(Y); assert(editor.wheel.octet[3]==40);
    fail_alloc=true; KEY(A); fail_alloc=false;
    assert(is_error && !c.host_index && !strcmp(c.address,"192.168.10.31"));
    KEY(Y); KEY(Y); KEY(A);
    assert(c.host_index==1 && state==STATE_START_STEAM);
    assert(!strcmp(c.hosts[0],"192.168.10.31"));
    state=STATE_DISCONNECTED; KEY(Y); KEY(X);
    strcpy(host_text,"wrong.test"); KEY(A);
    assert(page==HOME && is_error && !strcmp(c.address,"192.168.10.40"));
    assert(state==STATE_DISCONNECTED && c.host_index==1);
    KEY(Y); KEY(X); KEY(MINUS); KEY(PLUS);
    assert(!strcmp(host_text,"pc.home.arpa"));
    KEY(A); assert(c.host_index==2 && state==STATE_CONNECTING);
    assert(!strcmp(c.app,"Lab desktop"));
    assert(!strcmp(c.hosts[1],"192.168.10.40"));
    state=STATE_DISCONNECTED; KEY(MINUS); assert(!is_error);
    free(c.address); free(c.app); config_parse(0,NULL,&c);
    assert(c.host_index==2 && !strcmp(c.hosts[0],"192.168.10.31"));
    assert(!strcmp(c.hosts[1],"192.168.10.40") && !strcmp(c.hosts[2],"pc.home.arpa"));
}
