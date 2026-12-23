// SPDX-License-Identifier: GPL-3.0-or-later
static void trial_flows(void)
{
    menu_close();
    state=STATE_DISCONNECTED;
    KEY(LEFT);
    assert(page==REPORT && visible("Stream test"));
    shot("trial-first");
    tap_footer(VPAD_BUTTON_B);
    assert(page==HOME);
    have_report=true;
    mock_trial=(TrialResult){.width=854,.height=480,.fps=60,.bitrate=3500,
        .duration_us=TRIAL_US,.frames=3540,.p50_us=16667,.p95_us=17103,.p99_us=20450,
        .worst_us=266811,.gap33=16,.gap50=9,.gap100=2,.logged=true,.drops=2,.trims=1};
    for (int i=0;i<60;++i) mock_trial.bins[i]=60;
    const unsigned dips[]={3,4,0,9,23,14,7};
    for (int i=0;i<7;++i) mock_trial.bins[26+i]-=dips[i];
    tap(140,46);
    assert(page==REPORT && visible("59.00 FPS") && visible("Full minute"));
    shot("trial-report");
    tap_footer(VPAD_BUTTON_X);
    assert(visible("Frame gaps"));
    shot("trial-detail");
    KEY(X); assert(visible("Full minute"));
    KEY(Y); assert(visible("Stream test")); KEY(B); assert(visible("Full minute"));
    KEY(B); assert(page==HOME);
    mock_trial.duration_us=12345678; mock_trial.frames=720;
    mock_trial.logged=false; mock_trial.sd_error=true;
    KEY(LEFT); assert(visible("Short run")); KEY(X); KEY(B); KEY(B);
    mock_trial.lost=55555; mock_trial.trims=1333333;
    mock_trial.frames=0; mock_trial.worst_us=60000000;
    KEY(LEFT); assert(visible("Data loss")); KEY(X); KEY(B); KEY(B);
    mock_trial=(TrialResult){0};
    KEY(LEFT); assert(visible("Stream test")); KEY(B);
    have_report=false;
}
