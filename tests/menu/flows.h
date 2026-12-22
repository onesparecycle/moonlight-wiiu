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
    KEY(Y); assert(page==ADDRESS && cursor==3);
    KEY(RIGHT); assert(cursor==0);
    KEY(LEFT); assert(cursor==3);
    for (int i=0;i<10;i++) KEY(L);
    assert(octet[3]==0);
    KEY(DOWN); assert(octet[3]==255);
    KEY(UP); assert(octet[3]==0);
    KEY(B); assert(page==HOME && !c.address && !unsaved);
    KEY(Y); fail_alloc=true; KEY(A); fail_alloc=false;
    assert(is_error && !c.address && state==STATE_DISCONNECTED);
    c.address=strdup("");
    KEY(MINUS); assert(is_error);
    KEY(ZR); assert(state==STATE_DISCONNECTED);
    KEY(A); KEY(X); assert(page==ADDRESS);
    KEY(B); free(c.address);
    c.address=strdup("999.0.-1.8");
    KEY(Y); assert(!octet[0] && !octet[2]); KEY(B);
    free(c.address); c.address=NULL;
}

static void settings(void) {
    CONFIGURATION initial=c;
    KEY(PLUS); KEY(X); assert(row==0);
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
    KEY(UP); assert(app_index==7);
    KEY(DOWN); assert(!app_index);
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
    KEY(Y); assert(octet[3]==100); KEY(B); assert(!strcmp(c.address,"sunshine.local"));
    KEY(R); assert(!c.host_index && !strcmp(c.address,"192.168.1.111"));
    KEY(Y); assert(octet[3]==111); KEY(DOWN); KEY(A);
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
