// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "quick.h"
// Full test permission owns an isolated draft. Never pass it to the SD
// settings writer. The same host, app and current-game checks guard every run.
static struct {
    CONFIGURATION plan;
    TrialResult result;
    bool running,started,requested_stop,allow_taps;
    unsigned taps;
    uint32_t last_tap;
    int desktop,runs,sd,link,swap,mouse,slop,old_swap,old_mouse,old_slop;
    char uuid[96];
} qa;

bool menu_qa_running(void) { return qa.running; }

static bool qa_allowed(void)
{
    return live_qa() && live_now()-live_started<LIVE_SESSION_MS;
}

static void qa_restore(PCONFIGURATION c)
{
    qa.plan=*c;
    qa.swap=swap_buttons;
    qa.mouse=mouse_mode;
    qa.slop=pointer_slop;
}

static void qa_arm(PCONFIGURATION c,PSERVER_DATA s)
{
    memset(&qa,0,sizeof qa);
    qa_restore(c);
    qa.link=-1;
    strcpy(qa.uuid,s->uuid); // Checked by tune_requirement() on local confirmation.
}

static bool qa_start(PCONFIGURATION c)
{
    if (!qa_allowed() || !c->address || c->address!=qa.plan.address ||
        c->app!=qa.plan.app || !c->app || strcmp(c->app,"Desktop") ||
        qa.plan.dsu || qa.plan.viewonly || disable_gamepad ||
        config_host_protocol(c)!=HOST_SUNSHINE || c->warnings || c->recovery ||
        live_now()-live_started>LIVE_SESSION_MS-90000u) return false;
    memset(&tune,0,sizeof tune);
    tune.original=*c;
    strcpy(tune.uuid,qa.uuid);
    tune.desktop=qa.desktop;
    tune.active=qa.running=true;
    qa.started=qa.requested_stop=false;
    qa.old_swap=swap_buttons; qa.old_mouse=mouse_mode; qa.old_slop=pointer_slop;
    swap_buttons=qa.swap; mouse_mode=(mouse_modes)qa.mouse; pointer_slop=qa.slop;
    *c=qa.plan;
    c->quitappafter=false;
    // Keep an identical observation path in all automatic trials. User-selected
    // summary/per-frame logging is possible in the custom lab draft.
    if (!c->overlay && !c->logs) c->overlay=1;
    state=STATE_CONNECTING;
    return true;
}

static void qa_finish(void)
{
    // menu_tune_return has already restored the selected computer and config.
    swap_buttons=qa.old_swap; mouse_mode=(mouse_modes)qa.old_mouse; pointer_slop=qa.old_slop;
    qa.desktop=tune.desktop;
    const TrialResult *last=metrics_last_trial();
    if (qa.started) {
        ++qa.runs;
        qa.result=last ? *last : (TrialResult){0};
    }
    bool normal=qa.started && qa.requested_stop && qa_allowed();
    qa.running=tune.active=false;
    page=HOME;
    state=STATE_DISCONNECTED;
    dirty=true;
    if (!normal) {
        menu_live_shutdown();
        notice(ui_prefs.ru ? "Тест остановлен. Настройки восстановлены." :
               "Test stopped. Live closed and settings restored.",true);
    }
}

static bool qa_stream_action(const char *action)
{
    if (!qa_allowed() || !qa.running || !qa.started || state!=STATE_STREAMING) return false;
    if (!strcmp(action,"tap")) {
        uint32_t now=live_now();
        if (!qa.allow_taps || qa.taps>=12 || (qa.taps && now-qa.last_tap<500) ||
            !quick_lab(action)) return false;
        ++qa.taps;
        qa.last_tap=now;
        return true;
    }
    if (!strcmp(action,"padlab") && (!qa.allow_taps || qa.taps)) return false;
    if (!strcmp(action,"measure")) { metrics_restart_trial();return true; }
    if (!strcmp(action,"stop")) {
        qa.requested_stop=true;
        state=STATE_STOP_STREAM;
        return true;
    }
    return !strcmp(action,"inspect") || quick_lab(action);
}

static bool qa_action(const char *action,PCONFIGURATION c)
{
    if (!qa_allowed() || qa.running) return false;
    if (!strcmp(action,"inspect") || !strcmp(action,"results")) return true;
    if (remote_page && (page==LAB || page==OPTIONS) && !strcmp(action,"apply")) {
        if (lab_confirm || lab_blocker()>=0 || draft_protocol!=HOST_SUNSHINE ||
            draft_disabled || draft_route || draft.stream.streamingRemotely==STREAM_CFG_REMOTE)
            return false;
        qa.plan=draft;
        qa.plan.stream.audioConfiguration=channels[draft_channels];
        qa.plan.localaudio=draft_audio;
        qa.swap=draft_swap;qa.mouse=draft_touch;qa.slop=draft_slop;
        page=HOME;
        remote_page=false;
        dirty=true;
        return true;
    }
    if (page!=HOME) return false;
    if (!strcmp(action,"probe")) {
        qa.sd=doctor_write_check() ? 1 : -1;
        qa.link=wiiu_link_check();
    } else if (!strcmp(action,"testpad")) {
        open_help(c,live_server);
        help.topic=H_TEST;
        help.button=NULL;
        help.x=help.y=-1;
        page=PAD_TEST;
        remote_page=dirty=true;
    } else if (!strcmp(action,"start")) return qa_start(c);
    else if (!strcmp(action,"restore")) qa_restore(c);
    else {
        int id=!strcmp(action,"smooth") ? TUNE_SMOOTH : !strcmp(action,"response") ?
               TUNE_RESPONSIVE : !strcmp(action,"quality") ? TUNE_QUALITY : -1;
        if (id<0) return false;
        qa_restore(c);
        tune_profile(&qa.plan,id);
        qa.plan.logs=0;
        qa.plan.overlay=2;
    }
    return true;
}
