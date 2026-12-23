// SPDX-License-Identifier: GPL-3.0-or-later
// Drive real input dispatch, text bounds and back paths. Every address and
// diagnostic is synthetic. Opening help must never connect, save or pair.
static void help_flows(void)
{
    menu_close();
    state=STATE_DISCONNECTED;
    CONFIGURATION old=c;
    IpNetwork net=mock_net;
    int old_disable=disable_gamepad;
    bool was_dirty=unsaved;
    mock_net=(IpNetwork){{192,168,10,42},{255,255,255,0}};
    c=(CONFIGURATION){.app=strdup("Desktop"),.auto_discover=true};
    disable_gamepad=0;
    notice("",false);
    press(0);
    int reads=link_checks;
    KEY(STICK_R);
    assert(page==HELP && help.topic==H_START && visible("Help") && visible("Wii U   192.168.10.42"));
    assert(link_checks==reads+1);
    shot("help-start");
    assert(visible("Open WarpU (.wuhb) from the Wii U Menu"));
    KEY(B);
    mock_hbl=1;
    KEY(STICK_R);
    assert(visible("Open WarpU (.rpx) in Homebrew Launcher."));
    shot("help-start-hbl");
    KEY(B);
    mock_hbl=0;
    KEY(STICK_R);
    assert(link_checks==reads+3);
    int draws=locks;
    press(0); assert(locks==draws && link_checks==reads+3);
    for (int i=0;i<H_COUNT;++i) {
        assert((int)help.topic==i && visible(help_cards[i].name));
        KEY(DOWN);
    }
    assert(help.topic==H_START);
    KEY(UP); assert(help.topic==H_STEAM); KEY(DOWN);
    tap_footer(VPAD_BUTTON_R);
    assert(help.topic==H_WINDOWS); shot("help-windows");
    KEY(DOWN); assert(help.topic==H_MAC); shot("help-mac");
    KEY(LEFT); assert(help.topic==H_NET);
    KEY(RIGHT); assert(help.topic==H_MAC);
    KEY(L); assert(help.topic==H_START);
    tap_footer(VPAD_BUTTON_B); assert(page==HOME);
    tap(1104,543); assert(page==HELP);
    KEY(A); assert(page==COMPUTERS && browser.active);
    int scan=scans;
    tap(1113,41); assert(page==HELP && !browser.active && help.topic==H_START);
    KEY(B); assert(page==COMPUTERS && browser.active && scans==scan+1);
    snapshot.ms+=3000;
    press(0);
    KEY(ZR); assert(page==HELP && help.topic==H_HOST);
    shot("help-find");
    KEY(A); assert(page==ADDRESS && adding_host);
    KEY(B); assert(page==HOME && !c.address);
    KEY(DOWN); KEY(X); assert(page==HELP);
    KEY(B); assert(page==ABOUT); KEY(B); assert(page==HOME);
    assert(config_add_sunshine(&c,"192.168.10.25"));
    c.stream.width=854; c.stream.height=480; c.stream.fps=60; c.stream.bitrate=3500;
    c.logs=1;
    notice("Connection failed (4). Check the address and Sunshine.",true);
    press(0); shot("help-notice");
    mock_link=LINK_NO_IP;
    KEY(STICK_R); assert(page==HELP && help.topic==H_NET && visible("No IP address"));
    shot("help-offline");
    mock_link=LINK_NO_SOCKET;
    KEY(X); assert(visible("Socket unavailable")); shot("help-launch");
    assert(visible("Exit WarpU and boot the Wii U into Aroma."));
    mock_hbl=1;
    KEY(X);
    assert(visible("Try Homebrew Launcher via Mii Maker."));
    assert(!visible("Exit WarpU and boot the Wii U into Aroma."));
    shot("help-launch-hbl");
    mock_hbl=0;
    mock_link=LINK_LOCAL_ONLY;
    mock_net=(IpNetwork){{169,254,12,8},{255,255,0,0}};
    tap_footer(VPAD_BUTTON_X); assert(visible("Link-local address"));
    mock_link=LINK_OK;
    mock_net=(IpNetwork){{255,255,255,254},{255,255,255,0}};
    KEY(X); assert(visible("Wii U   255.255.255.254") && visible("Local check passed"));
    KEY(A); assert(page==COMPUTERS && browser.active);
    KEY(B); notice("Connection failed (4). Check the address and Sunshine.",true);
    KEY(STICK_R);
    KEY(B); assert(is_error && strstr(message_buffer,"Connection failed"));
    KEY(STICK_R); assert(help.topic==H_HOST); KEY(B);
    mock_net=(IpNetwork){{192,168,10,25},{255,255,255,0}};
    KEY(STICK_R); assert(visible("That is your Wii U address")); KEY(B);
    mock_net=(IpNetwork){{192,168,10,42},{255,255,255,0}};
    const struct { const char *reason; int topic; } cases[]={
        {"Network unavailable. Open WarpU from the Wii U Menu in Aroma.",H_NET},
        {"No local answer. Press Up to find computers.",H_HOST},
        {"Pairing failed (-1). Check the PIN and retry.",H_PAIR},
        {"No complete video frames. Lower the bitrate.",H_VIDEO},
        {"No video received. Check the host firewall and network.",H_VIDEO},
        {"Close protected content on the host and retry.",H_VIDEO},
        {"The host stopped capturing video.",H_VIDEO},
        {"Video conversion failed.",H_VIDEO},
        {"Stream startup failed (-1).",H_VIDEO},
        {"Controller input could not start.",H_CONTROLS},
        {"DSU unavailable. Check LAN IPv4, GamePad and UDP 26760.",H_DSU},
        {"Steam pairing missing.",H_STEAM},
        {"Save failed. Settings still apply until exit.",H_SD},
        {"Launch failed (-2). Check the host application.",H_VIDEO},
        {"Could not generate a pairing PIN.",H_PAIR},
        {"No apps available. Check the host's application list.",H_VIDEO},
        {"Unknown problem.",H_HOST}
    };
    for (int i=0; i<COUNT(cases); ++i) {
        notice(cases[i].reason,true); KEY(STICK_R);
        assert(page==HELP && (int)help.topic==cases[i].topic);
        KEY(B); assert(page==HOME && is_error && !strcmp(message_buffer,cases[i].reason));
    }
    notice("",false);
    KEY(STICK_R); assert(help.topic==H_HOST); KEY(B);
    c.warnings=1;
    KEY(STICK_R); assert(help.topic==H_SD); KEY(B);
    c.warnings=0;
    state=STATE_CONNECTED;
    bool paired=s.paired;
    s.paired=false; KEY(STICK_R); assert(help.topic==H_PAIR); KEY(B);
    s.paired=true;
    c.viewonly=1;
    KEY(STICK_R); assert(help.topic==H_CONTROLS && visible("View only is on"));
    shot("help-controls");
    KEY(R); assert(help.topic==H_WINDOWS); KEY(L);
    for (int i=0;i<5;i++) KEY(DOWN);
    assert(help.topic==H_CONTROLS);
    KEY(A); assert(page==OPTIONS && options[row].value==&draft_route && draft_route==1);
    KEY(LEFT); KEY(B); assert(c.viewonly && page==HOME);
    c.viewonly=0; disable_gamepad=1;
    KEY(STICK_R); assert(visible("GamePad input is off") && visible("Enable pad"));
    shot("help-disabled");
    KEY(B); assert(disable_gamepad==1);
    c.viewonly=1; unsaved=false;
    KEY(STICK_R); tap_footer(VPAD_BUTTON_A);
    assert(page==HELP && unsaved && !disable_gamepad && c.viewonly && visible("View only is on"));
    KEY(B); assert(page==HOME && !is_error && strstr(message_buffer,"enabled"));
    unsaved=was_dirty;
    c.viewonly=0; c.dsu=1;
    KEY(STICK_R); assert(help.topic==H_DSU);
    shot("help-dsu");
    KEY(B); c.dsu=0;
    KEY(STICK_R); assert(help.topic==H_CONTROLS);
    UiRect tile=help_tile(H_TEST);
    tap(tile.x+20,tile.y+30); assert(help.topic==H_TEST);
    tap_footer(VPAD_BUTTON_A); assert(page==PAD_TEST);
    KEY(A); KEY(X); KEY(Y); assert(page==PAD_TEST && visible("Y"));
    tap(344,419); assert(page==PAD_TEST && visible("344, 419"));
    shot("help-pad");
    KEY(B); assert(page==HELP && help.topic==H_TEST);
    KEY(A); assert(page==PAD_TEST && !visible("344, 419"));
    tap_footer(VPAD_BUTTON_B); assert(page==HELP);
    KEY(B);
    // Deep links only open an unmodified settings draft. Test Cancel on each.
    const struct { enum HelpTopic topic; int settings; } entries[]={
        {H_VIDEO,0},{H_CONTROLS,11},{H_WINDOWS,11},{H_MAC,11},{H_DSU,11},
        {H_TOUCH,14},{H_SOUND,7},{H_SD,5},{H_PAIR,-1},{H_STEAM,-1}
    };
    CONFIGURATION unchanged=c;
    for (int i=0;i<COUNT(entries);i++) {
        KEY(STICK_R);
        if (entries[i].topic>=H_WINDOWS) KEY(R);
        UiRect target=help_tile(entries[i].topic);
        tap(target.x+50,target.y+20);
        assert(page==HELP && help.topic==entries[i].topic);
        tap_footer(VPAD_BUTTON_A);
        if (entries[i].settings>=0) {
            assert(page==OPTIONS && row==entries[i].settings);
            KEY(RIGHT); KEY(B);
        }
        assert(page==HOME && !memcmp(&unchanged,&c,sizeof c));
    }
    s.paired=paired;
    assert(unsaved==was_dirty && state==STATE_CONNECTED);
    free(c.address); free(c.app); c=old;
    disable_gamepad=old_disable;
    mock_net=net;
    menu_close();
}
