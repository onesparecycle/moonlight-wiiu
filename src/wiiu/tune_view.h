// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calibration.h"
static const char *tune_names[]={"Smooth","Responsive","Quality"};

// Only scalar settings change during calibration. No menu action is allowed
// to modify host pointers until the snapshot has been restored.
static struct {
    CONFIGURATION original;
    TrialResult results[TUNE_COUNT];
    int goal,index,desktop;
    bool active,finished,confirm,compare;
    char uuid[96];
    const char *problem;
} tune;

#ifdef WARPU_LIVE
static bool qa_allowed(void);
static void qa_finish(void);
#endif

static void tune_open(void)
{
    memset(&tune,0,sizeof tune);
    page=TUNER;
}

bool menu_tuning(void) { return tune.active; }

static const char *tune_requirement(PCONFIGURATION c,PSERVER_DATA s)
{
    if (state!=STATE_CONNECTED || !s->paired || !s->uuid || !*s->uuid ||
        strlen(s->uuid)>=sizeof tune.uuid || config_host_protocol(c)!=HOST_SUNSHINE)
        return "Connect to a paired Sunshine PC first.";
    if (!c->app || strcmp(c->app,"Desktop")) return "Choose Desktop in Apps and come back.";
    if (c->dsu || c->viewonly || disable_gamepad) return "Enable GamePad and choose Direct first.";
    if (c->warnings || c->recovery) return "Resolve settings warnings and leave Recovery first.";
    return NULL;
}

static void tune_next(PCONFIGURATION c)
{
    *c=tune.original;
    tune_profile(c,tune.compare ? TUNE_RESPONSIVE : tune.index);
    c->overlay=2;
    c->logs=tune.compare ? tune.index : 0;
    c->quitappafter=false;
    state=STATE_CONNECTING;
}

// Recheck the selected PC and the Desktop ID after every resolution.
// A stale app list must never turn calibration into a resume of another game.
bool menu_tune_host(PSERVER_DATA s)
{
#ifdef WARPU_LIVE
    if (menu_qa_running() && !qa_allowed()) return false;
#endif
    return tune.active && s->paired && s->uuid && !strcmp(s->uuid,tune.uuid);
}

int menu_tune_desktop(GS_CLIENT client,PSERVER_DATA s)
{
    if (!menu_tune_host(s)) return 0;
    PAPP_LIST list=NULL;
    int id=0,count=0;
    if (gs_applist(client,s,&list)==GS_OK) {
        for(PAPP_LIST p=list;p;p=p->next) if(p->name && !strcmp(p->name,"Desktop")) {
            id=p->id;
            count++;
        }
        for(PAPP_LIST p=list;p;p=p->next)
            if(p->id==id && (!p->name || strcmp(p->name,"Desktop"))) count++;
    }
    menu_free_apps(list);
    if (!menu_tune_host(s)) return 0;
    if (count!=1 || id<=0 || (s->currentGame && s->currentGame!=id) ||
        (tune.desktop && tune.desktop!=id)) return 0;
    tune.desktop=id;
    return id;
}

void menu_tune_return(PCONFIGURATION c,bool complete)
{
    if (!tune.active) return;
    *c=tune.original;
    const TrialResult *r=metrics_last_trial();
#ifdef WARPU_LIVE
    if (menu_qa_running()) { qa_finish(); return; }
#endif
    if (complete && tune_matches(r,tune.compare ? TUNE_RESPONSIVE : tune.index)) {
        tune.results[tune.index++]=*r;
        if (tune.index<TUNE_COUNT) { tune_next(c); return; }
        tune.finished=true;
    } else {
        tune.problem="Test stopped. Original settings restored. Check Desktop and reconnect.";
    }
    tune.active=false;
    tune.confirm=false;
    state=STATE_DISCONNECTED;
    page=TUNER;
    dirty=true;
}

static void tune_input(PCONFIGURATION c,PSERVER_DATA s,uint32_t b)
{
    if (b&VPAD_BUTTON_B) {
        if (tune.confirm) tune.confirm=false;
        else page=HOME;
        return;
    }
    if (b&(VPAD_BUTTON_LEFT|VPAD_BUTTON_L|VPAD_BUTTON_RIGHT|VPAD_BUTTON_R)) {
        if (tune.compare) return;
        tune.goal=(tune.goal+((b&(VPAD_BUTTON_LEFT|VPAD_BUTTON_L)) ? 2 : 1))%3;
        tune.confirm=false;
        return;
    }
    if (!tune.finished && !tune.problem && (b&VPAD_BUTTON_Y)) {
        tune.compare=!tune.compare;
        tune.confirm=false;
        return;
    }
    if (tune.finished) {
        if (tune.compare) return;
        int winner=tune_best(tune.results,tune.goal);
        if (winner>=0 && (b&VPAD_BUTTON_A)) {
            tune_profile(c,winner);
            unsaved=true;
            notice("Test profile applied in memory. Press Minus to save it.",false);
            page=HOME;
        }
    } else if (!tune_requirement(c,s) && !tune.problem) {
        if (tune.confirm && (b&VPAD_BUTTON_X)) {
            strcpy(tune.uuid,s->uuid);
            tune.active=true;
            tune.original=*c;
            tune_next(c);
        } else if (b&VPAD_BUTTON_A) tune.confirm=true;
    }
}

static void tune_draw(PCONFIGURATION c,PSERVER_DATA s)
{
    const char *reason=tune.problem ? tune.problem : tune_requirement(c,s);
    int winner=tune.finished && !tune.compare ? tune_best(tune.results,tune.goal) : -1;
    header("Calibration");
    centered(62,55,23,338,TAG,tune.finished ? "Measured on client" : "Three Desktop runs");
    centered(895,55,23,320,TAG,tune.compare ? "SD test" : tune_names[tune.goal]);
    const char *modes[]={"SD off","Summary","Frame log"};
    const char *spec[]={"3000 kbps   /   FIFO   /   8 ms","3500 kbps   /   Newest   /   4 ms","5000 kbps   /   FIFO   /   8 ms"};
    for (int i=0;i<TUNE_COUNT;i++) {
        int y=122+i*110;
        ui_face(ui_rect(62,y,1156,97),22,i==winner ? UI_SELECTED : UI_NORMAL);
        label(95,y+59,30,236,TAG,"%s",tr(tune.compare ? modes[i] : tune_names[i]));
        if (tune.finished) {
            const TrialResult *r=tune.results+i;
            label(348,y+42,24,600,INK,"%u.%02u FPS    /    p99 %u.%u ms    /    %u kbps",
                r->frames/60,(r->frames%60)*100/60,r->p99_us/1000,r->p99_us/100%10,r->bitrate);
            label(348,y+74,21,655,MUTED,"Q %u + %u ms   /   Slow x%u   /   Drop %u",
                r->mean_display_us/1000,r->mean_audio_us/1000,r->slow_run,r->drops);
            bool bad_sd=tune.compare && i && (!r->logged || r->limited || r->sd_error);
            bool pass=!bad_sd && tune_pass(r,tune.compare ? TUNE_RESPONSIVE : i);
            centered(996,y+57,24,188,pass?TAG:WARNING,
                     bad_sd ? "SD error" : winner==i ? "Suggested" : pass ? "Passed" : "Check");
        } else {
            label(353,y+58,26,596,INK,"%s",tr(spec[tune.compare ? TUNE_RESPONSIVE : i]));
            label(956,y+58,24,233,MUTED,"%s",tr((tune.compare || i==1) ? "SDL 512 / 40 ms" : "SDL 1024 / 60 ms"));
        }
    }
    const char *goals[]={"Prefer steady frames and fewer drops.",
        "Prefer short queues and faster polling. This is not a latency measurement.",
        "Prefer the highest bitrate that passed the checks."};
    paragraph(79,497,25,1110,TAG,tune.compare ?
        "Same stream settings. Only SD logging changes. Check p99 and drops." : goals[tune.goal]);
    const char *help_text=tune.finished && tune.compare ? "Original settings restored. B returns to Home." :
        tune.finished ? (winner<0 ? "No reliable result. Keep your original settings." :
        "A applies the suggested profile in memory. B keeps your original settings.") :
        reason ? reason : tune.confirm ? "X starts three reconnects. Disconnect in Quick controls to cancel." :
        "Loop the motion test with audio. Allow 4 minutes. Keep the scene running.";
    paragraph(79,575,24,1110,reason && !tune.finished ? WARNING : INK,help_text);
    struct key_hint keys[]={{"B","Back"},{"L/R","Goal"},{tune.confirm ? "X":"A",
        tune.finished ? "Apply" : tune.confirm ? "Start" : "Review"}};
    if (tune.compare || (!tune.finished && !reason)) {
        struct key_hint test[]={{"B","Back"},{"Y",tune.compare ? "Profiles" : "SD test"},
            {tune.confirm ? "X":"A",tune.confirm ? "Start" : "Review"},{"L/R","Goal"}};
        footer(test,tune.finished || reason ? 1 : tune.compare ? 3 : 4);
        return;
    }
    footer(keys,tune.finished ? (winner<0 ? 2 : 3) : (reason ? 2 : 3));
}
