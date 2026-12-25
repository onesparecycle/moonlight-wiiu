// SPDX-License-Identifier: GPL-3.0-or-later
static void tune_flows(void)
{
    CONFIGURATION old=c;
    SERVER_DATA previous=s;
    int pad=disable_gamepad, changed=unsaved;
    bool ru=ui_prefs.ru;
    menu_close(); state=STATE_DISCONNECTED;
    c=(CONFIGURATION){.app=strdup("Desktop"),.address=strdup("192.168.1.25"),.host_count=1,
                      .audio_ax=1,.quitappafter=true,.logs=2,.overlay=0};
    strcpy(c.hosts[0],c.address);
    c.stream.bitrate=2100;
    disable_gamepad=0;
    s=(SERVER_DATA){.uuid="tester",.paired=true};
    KEY(LEFT);tap_footer(VPAD_BUTTON_PLUS);KEY(A);KEY(X);
    assert(!menu_tuning() && visible("Connect to a paired Sunshine PC first."));KEY(B);
    state=STATE_CONNECTED;
    CONFIGURATION original=c;
    KEY(LEFT);tap_footer(VPAD_BUTTON_PLUS);
    assert(page==TUNER && visible("Three Desktop runs"));
    KEY(Y);assert(tune.compare);
    KEY(A);KEY(X);
    for (int i=0;i<3;i++) {
        assert(menu_tuning() && c.logs==i && c.stream.bitrate==3500 && c.audio_samples==512);
        have_report=true;
        mock_trial=(TrialResult){.width=854,.height=480,.fps=60,.bitrate=3500,
            .duration_us=TRIAL_US,.frames=3600,.p95_us=17000,.p99_us=18000,.worst_us=19000,
            .have_audio_queue=true,.have_display_queue=true,.audio_blocks=100,.logged=i==1};
        menu_tune_return(&c,true);
    }
    KEY(A);assert(tune.finished && visible("SD error") && !memcmp(&c,&original,sizeof c));
    shot("392-sd-test");KEY(B);
    state=STATE_CONNECTED;KEY(LEFT);tap_footer(VPAD_BUTTON_PLUS);
    tap_footer(VPAD_BUTTON_A);KEY(B);assert(!menu_tuning() && !tune.confirm);
    KEY(A);tap_footer(VPAD_BUTTON_X);assert(menu_tuning());
    menu_tune_return(&c,false);
    assert(!memcmp(&c,&original,sizeof c));KEY(B);
    state=STATE_CONNECTED;ui_prefs.ru=true;
    KEY(LEFT);KEY(PLUS);assert(visible("Калибровка"));shot("39-tune-ru");
    KEY(A);KEY(X);have_report=true;
    for(int i=0;i<TUNE_COUNT;++i) {
        assert(menu_tuning() && c.logs==0 && !c.quitappafter && !c.audio_ax);
        assert(c.stream.bitrate==tune_rates[i] && c.stream.fps==60);
        mock_trial=(TrialResult){.width=854,.height=480,.fps=60,.bitrate=tune_rates[i],
            .duration_us=TRIAL_US,.frames=3598,.p99_us=19000,.p95_us=17200+i*500,.worst_us=26000,
            .have_audio_queue=true,.have_display_queue=true,.audio_blocks=100,
            .mean_display_us=2000,.mean_audio_us=i==1 ? 25000 : 45000};
        menu_tune_return(&c,true);
    }
    assert(!menu_tuning() && tune.finished && !memcmp(&c,&original,sizeof c));
    assert(tune_best(tune.results,TUNE_SMOOTH)==0);
    assert(tune_best(tune.results,TUNE_RESPONSIVE)==1);
    assert(tune_best(tune.results,TUNE_QUALITY)==2);
    TrialResult fast=tune.results[2];
    tune.results[2].frames=3570;
    tune.results[2].gap33=tune.results[2].drops=30;
    tune.results[2].worst_us=33334;
    assert(tune_best(tune.results,TUNE_QUALITY)==1);
    tune.results[2]=fast;
    tune.results[2].p99_us=25001;
    assert(!tune_steady(&tune.results[2]));
    tune.results[2]=fast;
    tune.results[2].drops=1;
    assert(!tune_steady(&tune.results[2]));
    tune.results[2]=fast;
    KEY(R);shot("39-calibration-ru");KEY(R);
    KEY(A);assert(page==HOME && c.stream.bitrate==5000 && unsaved && c.logs==2 && c.quitappafter);
    for(int i=0;i<TUNE_COUNT;i++) {
        TrialResult r=tune.results[i];
        r.duration_us--;assert(!tune_pass(&r,i));
        r=tune.results[i];r.lost=1;assert(!tune_pass(&r,i));
        r=tune.results[i];r.have_audio_queue=false;assert(!tune_pass(&r,i));
        r=tune.results[i];r.trims=1;assert(!tune_pass(&r,i));
        r=tune.results[i];r.bitrate++;assert(!tune_matches(&r,i));
        tune.results[i].frames=3200;
    }
    assert(tune_best(tune.results,TUNE_SMOOTH)<0);
    have_report=false;mock_trial=(TrialResult){0};
    free(c.address);free(c.app);c=old;s=previous;ui_prefs.ru=ru;
    disable_gamepad=pad;unsaved=changed;menu_close();
}
