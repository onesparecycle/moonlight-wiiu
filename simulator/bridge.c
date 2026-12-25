// SPDX-License-Identifier: GPL-3.0-or-later
// Use the very same menu, hit testing, controls and configuration parser.
// Only hardware, the render target and peers are replaced for this preview.
#include "menu.c"
#include "menu_touch.h"
#include "quick.h"
#include "dsu_server.h"
#include "storage.h"

#define API(n) __attribute__((export_name(#n)))
void Font_Draw_TVDRC(void) {}

_Atomic int state;
int is_error, autostream, swap_buttons, disable_gamepad;
mouse_modes mouse_mode;
char message_buffer[1024];

static CONFIGURATION cfg;
static SERVER_DATA host;
static IpPlatformInput sample;
static uint32_t trigger;
static int scenario, hbl;
static bool paired, playing, pairing, simulated_dsu, have_report, steam_session;
static uint32_t stop_begin;
static bool stopping;
static TrialResult trial;
static uint32_t began;

static char active_app[256];

enum SimFault { LIVE, UNPAIRED, NO_IP, NO_SOCKET, MISSING, NO_VIDEO, NO_PAD, SD_FAULT, STALL };

int wiiu_proc_uses_hbl_return(void) { return hbl; }
bool storage_prepare(void) { return true; }
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION conf) { memset(conf,0,sizeof *conf); }
uint32_t wiiu_input_buttons_triggered(void) { return trigger; }
IpPlatformInput ip_platform_input(void) { return sample; }
enum wiiu_link wiiu_link_check(void) {
    return scenario == NO_IP ? LINK_NO_IP : scenario == NO_SOCKET ? LINK_NO_SOCKET : LINK_OK;
}
bool ip_platform_local(IpNetwork *net) {
    *net=(IpNetwork){{192,168,10,42},{255,255,255,0}};
    return scenario != NO_IP;
}
WakeResult wake_send(const char *address) {
    (void)address;
    return wiiu_link_check()==LINK_OK ? WAKE_SENT : WAKE_SEND_FAILED;
}
void artwork_load_page(PAPP_LIST apps,int first) { (void)apps; (void)first; }
const uint8_t *artwork_get(int slot) { (void)slot; return NULL; }
void artwork_clear(void) {}
enum DsuStatus dsu_status(void) { return simulated_dsu ? DSU_SUBSCRIBED : DSU_INACTIVE; }

const TrialResult *metrics_last_trial(void) { return have_report ? &trial : NULL; }
int metrics_trial_progress(void) {
    if (!cfg.logs && !cfg.overlay) return TRIAL_OFF;
    uint32_t seconds=(sample.ms-began)/1000;
    return seconds>=TRIAL_TOTAL ? TRIAL_TOTAL : (int)seconds;
}
void metrics_restart_trial(void) { began=sample.ms; }
static void example_trial(void) {
    have_report=true;
    bool slow=scenario==STALL;
    trial=(TrialResult){.duration_us=TRIAL_US,.frames=slow ? 3324 : 3599,.p50_us=16667,
        .p95_us=slow ? 34500 : 16800,.p99_us=slow ? 56000 : 17800,.worst_us=slow ? 131000 : 22500,
        .gap33=slow ? 166 : 0,.gap50=slow ? 41 : 0,.gap100=slow ? 3 : 0,.drops=slow ? 15 : 0,
        .trims=slow ? 8 : 0,.video_draws=slow ? 3324 : 3599,.audio_blocks=15000,
        .have_display_queue=true,.have_audio_queue=true,.mean_display_us=slow ? 22000 : 4000,
        .mean_audio_us=20000,.width=cfg.stream.width,.height=cfg.stream.height,
        .fps=cfg.stream.fps,.bitrate=cfg.stream.bitrate,.logged=false};
    for (int i=0;i<60;++i) trial.bins[i]=slow ? (i%5==1 ? 37 : 60) : (i==5 ? 59 : 60);
    if (cfg.stream.fps!=60) {
        trial.frames=trial.video_draws=cfg.stream.fps*60;
        trial.p50_us=trial.p95_us=trial.p99_us=trial.worst_us=1000000/cfg.stream.fps;
        for (int i=0;i<60;++i) trial.bins[i]=cfg.stream.fps;
        trial.gap33=trial.gap50=trial.gap100=trial.drops=trial.trims=0;
    }
}

bool bonjour_open(Bonjour *b,const IpNetwork *net,const char *target,uint32_t ms) {
    (void)net; (void)target;
    b->failed=wiiu_link_check()!=LINK_OK; b->active=!b->failed; b->count=0;
    b->started_ms=ms;
    return b->active;
}
bool bonjour_poll(Bonjour *b,uint32_t ms) {
    if (!b->active || ms-b->started_ms<420) return false;
    b->active=false;
    if (scenario!=MISSING) {
        b->hosts[0]=(MdnsHost){"Game room","play.local",{192,168,10,21},47989};
        b->hosts[1]=(MdnsHost){"Studio Mac","studio.local",{192,168,10,22},47989};
        b->hosts[2]=(MdnsHost){"Arcade","arcade.local",{192,168,10,23},47989};
        b->count=3;
    }
    return true;
}
void bonjour_close(Bonjour *b) { b->active=false; }
static const char *titles[]={
    "Desktop","Pocket Rally","Orbit Express","Café Racer","Cloud Patrol","Big Picture",
    "Switch - Paper Planes","Switch - Night Train","Switch - Moss Trail","Switch - Skyline"
};
int gs_applist(GS_CLIENT hnd,const SERVER_DATA *server,PAPP_LIST *list) {
    (void)hnd; (void)server;
    *list=NULL;
    for (int i=COUNT(titles)-1;i>=0;--i) {
        PAPP_LIST node=calloc(1,sizeof *node);
        if (!node || !(node->name=strdup(titles[i]))) {
            free(node);
            menu_free_apps(*list);
            *list=NULL;
            return GS_OUT_OF_MEMORY;
        }
        node->next=*list;
        *list=node;
        node->id=300+i;
    }
    return GS_OK;
}

static void connect_host(void) {
    bool mac=cfg.address && (!strcmp(cfg.address,"studio.local") || !strcmp(cfg.address,"192.168.10.22"));
    bool arcade=cfg.address && (!strcmp(cfg.address,"arcade.local") || !strcmp(cfg.address,"192.168.10.23"));
    host=(SERVER_DATA){.uuid=mac ? "studio-001" : arcade ? "arcade-001" : "play-001",
        .hostname=mac ? "Studio Mac" : arcade ? "Arcade" : "Game room",.paired=paired};
    host.serverInfo.address=mac ? "192.168.10.22" : arcade ? "192.168.10.23" : "192.168.10.21";
    if (wiiu_link_check()!=LINK_OK || scenario==MISSING) {
        state=STATE_DISCONNECTED;
        notice(scenario==MISSING ? "Connection failed (4). Check the address and Sunshine." :
            "Network unavailable. Press R3 for help.",true);
    } else {
        state=STATE_CONNECTED;
        pair_history_record(cfg.address,host.paired);
        notice("",false);
    }
    shelf_connect_result(&cfg,&host,false);
    if (menu_tuning()) {
        if (state==STATE_CONNECTED && menu_tune_desktop(NULL,&host)) state=STATE_START_STREAM;
        else menu_tune_return(&cfg,false);
    }
}
API(language) void language(int ru) {
    locale_load();
    if (page==APPEARANCE) appearance_input(VPAD_BUTTON_B);
    ui_prefs.ru=!!ru;
    locale_store();
    dirty=true;
}
API(selected_language) int selected_language(void) {
    locale_load();
    return page==APPEARANCE ? -1 : ui_prefs.ru;
}
API(start) void start(int fault,int launch,int fresh) {
    hbl=launch;
    scenario=fault;
    if (fresh==2) config_safe_start(&cfg);
    else config_parse(0,NULL,&cfg);
    paired=fault!=UNPAIRED;
    state=STATE_DISCONNECTED;
    if (fresh==2) menu_open_recovery();
    else if (cfg.address && !fresh && config_host_protocol(&cfg)==HOST_SUNSHINE) connect_host();
    else if (!cfg.address && cfg.auto_discover) menu_open_hosts(&cfg);
    if (fault==NO_PAD) disable_gamepad=1;
    if (fresh!=2 && fault==MISSING) menu_open_hosts(&cfg);
    if (fault==STALL && fresh!=2) { example_trial(); report_view=SUMMARY_VIEW; page=REPORT; }
    if (fresh!=2 && (fault==NO_IP || fault==NO_SOCKET || fault==NO_PAD || fault==SD_FAULT)) {
        open_help(&cfg,&host);
        help_input(&cfg,VPAD_BUTTON_Y);
    }
}
API(mode) int mode(void) {
    if (!playing) return pairing ? 3 : 0;
    if (quick_legacy_preview()) return 4;
    return quick_blocked() ? 2 : 1;
}
API(tuning) int tuning(void) {
    return menu_tuning();
}
API(round_number) int round_number(void) {
    if (menu_tuning()) return tune.index+1;
    return 0;
}
API(hint) int hint(void) {
    switch (page) {
        case LAB:return 1;
        case DOCTOR:return 2;
        case TUNER:return 3;
        case GAME_SHELF:return 4;
        case APPS:return 5;
        case REPORT:return 6;
        case APPEARANCE:return 7;
        case ADDRESS:return 8;
        case OPTIONS:return 9;
        case COMPUTERS:return 10;
        default:return 0;
    }
}
API(app) const char *app(void) { return active_app; }
API(version) const char *version(void) { return VERSION_STRING; }
API(warnings) int warnings(void) { return cfg.warnings; }
API(action) void action(int command) {
    if (page==APPEARANCE) appearance_input(VPAD_BUTTON_B);
    menu_close();
    if (command==1) menu_open_hosts(&cfg);
    if (command==2) open_settings(&cfg,0);
    if (command==3) open_help(&cfg,&host);
    if (command==4) { example_trial(); report_view=SUMMARY_VIEW; page=REPORT; }
    if (command==5) edit_address(&cfg);
    if (command==6) { open_help(&cfg,&host); help_input(&cfg,VPAD_BUTTON_Y); }
    if (command==7) { open_settings(&cfg,0); options_input(&cfg,VPAD_BUTTON_X); }
    if (command==8) {
        if (cfg.address) home_input(&cfg,NULL,&host,VPAD_BUTTON_STICK_L);
        else menu_open_hosts(&cfg);
    }
    if (command==9) menu_open_recovery();
    if (command==10) tune_open();
    if (command==11) appearance_open();
    dirty=true;
}
API(tick) void tick(uint32_t ms,uint32_t hold,int x,int y,float sx,float sy) {
    trigger=hold&~sample.hold;
    sample=(IpPlatformInput){ms,hold,sx,sy,true,true,x>=0,x>=0,x,y};
    if (pairing) {
        if (trigger & (VPAD_BUTTON_A|VPAD_BUTTON_B)) {
            pairing=false;
            paired=!!(trigger&VPAD_BUTTON_A);
            connect_host();
        }
        else return;
        trigger=0;
    }
    bool consumed=playing && quick_input(hold,trigger);
    if (playing && !consumed && menu_tuning() && (ms-began>=1400 || (trigger&VPAD_BUTTON_B))) {
        bool completed=!(trigger&VPAD_BUTTON_B);
        playing=false;
        if (completed) example_trial();
        state=STATE_CONNECTED;
        trigger=0;
        menu_tune_return(&cfg,completed);
    }
    if (playing) {
        uint32_t chord=VPAD_BUTTON_L|VPAD_BUTTON_R|VPAD_BUTTON_MINUS;
        if (consumed || (hold&chord)!=chord) stopping=false;
        else if (!stopping) { stopping=true; stop_begin=ms; }
        if (quick_stop()!=QUICK_CONTINUE || (stopping && ms-stop_begin>=750)) {
            playing=false;
            example_trial();
            state=steam_session ? STATE_DISCONNECTED : STATE_CONNECTED;
            shelf_flush();
            if (menu_tuning()) menu_tune_return(&cfg,false);
            else
            notice("Simulation finished. Press Left for a sample report.",false);
            trigger=0;
        } else {
            quick_prepare();
            return;
        }
    }
    menu_touch_begin_poll();
    VPADTouchData touch={x,y,x>=0,VPAD_VALID};
    menu_touch_sample(&touch);
    menu_update(&cfg,NULL,&host);
    if (state==STATE_CONNECTING) connect_host();
    if (state==STATE_PAIRING) {
        menu_pair("1234",cfg.address);
        pairing=true;
    }
    if (state==STATE_START_STREAM || state==STATE_START_STEAM) {
        SwitchLaunch sw={0};
        steam_session=state==STATE_START_STEAM;
        bool is_switch=menu_take_switch(&sw);
        const char *selected=is_switch ? sw.name : steam_session ? "Steam Remote Play" : cfg.app;
        ShelfGame game={0};
        bool motion=is_switch && sw.motion;
        if (shelf_take(&game)) {
            if (!shelf_verify(NULL,&host,&cfg,&game)) return;
            selected=game.name;
            motion=game.motion;
            is_switch=game.is_switch;
        }
        snprintf(active_app,sizeof active_app,"%s",selected);
        if (scenario==NO_VIDEO) {
            trial=(TrialResult){0};
            have_report=true;
            state=STATE_CONNECTED;
            if (menu_tuning()) menu_tune_return(&cfg,false);
            notice("No complete video frames. Lower the bitrate.",true);
        } else {
            if (!steam_session && !menu_tuning()) {
                for (int i=0;i<COUNT(titles);++i) if (!strcmp(titles[i],selected))
                    shelf_note_stream(&cfg,&host,300+i,selected,is_switch,motion);
            }
            quick_reset(steam_session,cfg.overlay!=0);
            simulated_dsu=cfg.dsu||is_switch;
            stopping=false;
            playing=true;
            metrics_restart_trial();
            state=STATE_STREAMING;
        }
    }
}
