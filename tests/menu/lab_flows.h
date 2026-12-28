// SPDX-License-Identifier: GPL-3.0-or-later
static void lab_flows(void)
{
    CONFIGURATION old=c;
    int pad=disable_gamepad, radius=pointer_slop, was_dirty=unsaved;
    bool old_swap=swap_buttons;
    mouse_modes old_mouse=mouse_mode;
    int old_auto=autostream;
    menu_close(); state=STATE_DISCONNECTED;
    c=(CONFIGURATION){.app=strdup("Desktop"),.address=strdup("192.168.1.25"),.host_count=1};
    strcpy(c.hosts[0],c.address);
    c.stream.width=854;c.stream.height=480;c.stream.fps=60;c.stream.audioConfiguration=AUDIO_CONFIGURATION_STEREO;
    c.input_poll_ms=8;c.audio_samples=1024;c.audio_queue_ms=60;
    disable_gamepad=0;pointer_slop=0;mouse_mode=MOUSE_MODE_RELATIVE;
    KEY(PLUS); tap(120,49); assert(page==LAB && lab==F_LATEST);
    CONFIGURATION original=c;
    ui_prefs.ru=true;KEY(DOWN);KEY(UP);
    assert(visible("Все настройки"));
    for (int i=0;i<F_COUNT;i++) {
        assert(visible(tr(lab_fields[i].title)));
        KEY(DOWN);
    }
    ui_prefs.ru=false;KEY(DOWN);KEY(UP);
    for(int i=0;i<F_COUNT;i++) {
        assert(lab==i && visible(lab_fields[i].title));
        int before=*lab_fields[i].value;
        KEY(RIGHT);assert(*lab_fields[i].value!=before);
        KEY(LEFT);
        KEY(DOWN);
    }
    assert(!lab);
    KEY(B);assert(page==HOME && !memcmp(&c,&original,sizeof c) && !pointer_slop);
    // The short final page supports shoulder buttons, D-pad wrap and touch.
    KEY(PLUS);KEY(X);KEY(L);
    assert(lab==F_LEVELS && visible("7 / 7    Display color") && visible("video_levels"));
    shot("color");
    ui_prefs.ru=true; KEY(DOWN); KEY(UP); shot("color-auto-ru"); ui_prefs.ru=false;
    tap(160,280); assert(lab==F_MATRIX && visible("video_matrix"));
    tap(160,544); assert(lab==F_FEEDBACK); tap(160,280);
    KEY(R); assert(lab==F_AGE);
    KEY(UP);KEY(UP);assert(lab==F_FEEDBACK);shot("home-feedback");KEY(UP);assert(lab==F_HOME_TV);shot("home-tv-check");KEY(UP);assert(lab==F_CHROMA);KEY(UP); assert(lab==F_MATRIX);
    KEY(UP);KEY(UP); assert(lab==F_PROTOCOL);
    KEY(R); assert(lab==F_FEEDBACK);KEY(UP);KEY(UP);KEY(UP);
    ui_prefs.ru=true;
    draft_protocol=HOST_STEAM;
    KEY(UP); assert(visible("Авто") && strstr(tr(lab_note(lab).why),"Steam"));
    KEY(DOWN); assert(visible("Цветовая матрица"));
    KEY(LEFT); assert(visible("BT.709") && visible("Цветовая матрица"));
    KEY(UP);KEY(LEFT); assert(visible("Как раньше") && visible("Диапазон на Wii U"));
    KEY(DOWN); assert(lab_note(lab).why && visible("BT.709"));
    shot("color-ru");
    ui_prefs.ru=false;
    KEY(B);assert(page==HOME && !memcmp(&c,&original,sizeof c));
    KEY(PLUS);KEY(L);KEY(DOWN);KEY(DOWN);KEY(DOWN);KEY(X);
    assert(page==LAB && lab==F_LEVELS);
    KEY(RIGHT);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);KEY(A);
    assert(c.chroma_filter);
    assert(page==HOME && c.video_levels==VIDEO_LEVELS_FULL && c.video_matrix==VIDEO_MATRIX_601);
    assert(c.stream.colorRange==original.stream.colorRange);
    KEY(PLUS); KEY(X); KEY(RIGHT); KEY(DOWN); KEY(RIGHT);
    assert(lab_note(lab).fix && draft.latest_frame && draft.display_age_ms);
    KEY(LEFT); KEY(LEFT); assert(draft.display_age_ms==-1 && visible("Auto"));
    KEY(RIGHT); KEY(RIGHT); assert(draft.display_age_ms==8);
    shot("39-age"); KEY(Y); assert(lab_confirm); KEY(B);assert(draft.latest_frame);
    KEY(Y);KEY(X); assert(!draft.latest_frame && !lab_confirm);
    KEY(R);KEY(RIGHT);KEY(UP); KEY(RIGHT);assert(draft.audio_ax && lab_note(F_AX).fix);
    KEY(Y);shot("39-ax");KEY(X); assert(!draft_channels && draft.audio_ax);
    KEY(R);KEY(DOWN);KEY(RIGHT);KEY(RIGHT);
    assert(draft.input_poll_ms==16);
    KEY(RIGHT);KEY(UP);KEY(RIGHT);assert(lab_note(lab).fix);
    KEY(Y);KEY(X);assert(draft.input_poll_ms==8);
    draft_route=3;draft_disabled=1;
    KEY(A); assert(page==LAB && lab==F_ROUTE && lab_note(lab).blocked);
    shot("39-block");ui_prefs.ru=true; KEY(UP);KEY(DOWN);shot("39-block-ru");ui_prefs.ru=false;KEY(Y);KEY(X); assert(!draft_disabled);
    draft.stream.streamingRemotely=STREAM_CFG_REMOTE;
    KEY(PLUS); assert(page==LAB && lab==F_ROUTE);
    KEY(Y); KEY(X); assert(!draft_route);
    tap(160,177);assert(lab==F_ADAPT);
    KEY(R);KEY(DOWN);tap(1120,218);assert(draft_slop==1 && lab_note(lab).fix);
    KEY(Y);KEY(X);assert(draft_touch==MOUSE_MODE_ABSOLUTE);
    KEY(A); assert(page==HOME && c.audio_ax && !c.dsu && pointer_slop==1 && c.adaptive_poll);
    KEY(PLUS);KEY(X);draft_protocol=HOST_STEAM;
    c.host_count=draft.host_count=2;
    strcpy(c.hosts[1],"192.168.1.26");strcpy(draft.hosts[1],c.hosts[1]);
    c.stream.bitrate=3000;draft.stream.bitrate=5000;
    for(int i=0;i<F_COUNT;i++){ assert(lab==i); KEY(DOWN); }
    KEY(A);assert(page==LAB && lab==F_NET);
    KEY(Y);KEY(X);KEY(A);assert(config_host_protocol(&c)==HOST_STEAM && state==STATE_DISCONNECTED);
    assert(c.stream.bitrate==5000 && config_select_host(&c,1) && c.stream.bitrate==3000);
    free(c.address);free(c.app);c=old;disable_gamepad=pad;pointer_slop=radius;
    swap_buttons=old_swap;autostream=old_auto;mouse_mode=old_mouse;
    unsaved=was_dirty;menu_close();
}
