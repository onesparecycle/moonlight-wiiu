// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "live_worker.h"
// Main thread only. No raw controller injection, host strings or log lines.
static bool remote_page,live_confirm,live_failed;
static int live_requested;
static bool live_telemetry;
static uint32_t previous_window,pressure_windows,max_pressure_p95;
static uint32_t live_previous,live_started;
static char live_ip[16];
static PCONFIGURATION live_config;
static PSERVER_DATA live_server;

static uint32_t live_now(void)
{
#ifdef WARPU_LIVE_TEST
    return ip_platform_input().ms;
#else
    return (uint32_t)LiGetMillis();
#endif
}

#include "qa_view.h"

void menu_live_shutdown(void)
{
    if (decoder_page) { bench_stop(); decoder_page=false; }
    quick_lab("normal");
    live_worker_stop();
    live_telemetry=false;
    previous_window=pressure_windows=max_pressure_p95=0;
    live_close();
    if (qa.running) state=STATE_STOP_STREAM;
    else {
        if (remote_page && (page==LAB || page==OPTIONS)) { page=HOME; dirty=true; }
        memset(&qa,0,sizeof qa);
    }
    remote_page=live_confirm=false;
    live_requested=0;
    *live_ip=0;
}

static void live_enter(void)
{
    page=LIVE_VIEW;
    live_requested=live_qa() ? 2 : live_control();
    live_telemetry=live_push_allowed();
    live_confirm=false;
    live_failed=false;
}

static void live_input(PCONFIGURATION c,PSERVER_DATA s,uint32_t buttons)
{
    if ((buttons&VPAD_BUTTON_B) && live_confirm) live_confirm=false;
    else if (buttons&VPAD_BUTTON_B) page=ABOUT;
    else if (live_active()) {
        if (buttons&VPAD_BUTTON_Y) menu_live_shutdown();
    } else if ((buttons&VPAD_BUTTON_PLUS) && !live_confirm) {
        decoder_page=true;
    } else if ((buttons&VPAD_BUTTON_Y) && !live_confirm) {
        live_telemetry=!live_telemetry;
    } else if (buttons&(VPAD_BUTTON_RIGHT|VPAD_BUTTON_LEFT|VPAD_BUTTON_R)) {
        live_requested=(live_requested+((buttons&VPAD_BUTTON_LEFT) ? 2 : 1))%3;
        live_confirm=false;
        live_failed=false;
    } else if (live_requested==2 && !live_confirm && (buttons&VPAD_BUTTON_X)) {
        live_confirm=!tune_requirement(c,s) && c->address && *c->address;
        live_failed=!live_confirm;
    } else if ((live_requested!=2 && (buttons&VPAD_BUTTON_X)) ||
               (live_confirm && (buttons&(VPAD_BUTTON_A|VPAD_BUTTON_ZL)))) {
        if (live_requested==2 && tune_requirement(c,s)) { live_confirm=false; live_failed=true; return; }
        live_confirm=false;
        IpNetwork net={0};
        live_previous=live_started=live_now();
        live_failed=!ip_platform_local(&net) ||
            !live_open(net.local,net.mask,live_requested,live_started);
        if (!live_failed) {
            live_allow_push(live_telemetry);
            if (!live_worker_start(live_started)) {
                live_close();
                live_failed=true;
            }
        }
        if (!live_failed) {
            ip_format(net.local,live_ip);
            if (live_qa()) {
                qa_arm(c,s);
                qa.allow_taps=(buttons&VPAD_BUTTON_ZL)!=0;
            }
        }
    }
}

static void live_draw(PCONFIGURATION c,PSERVER_DATA s)
{
    bool ru=ui_prefs.ru,on=live_active();
    header("WarpU Live");
    centered(884,54,22,341,live_telemetry ? WARNING : TAG,live_telemetry ?
             (ru ? "Телеметрия до 1 Гц" : "Telemetry up to 1 Hz") :
             (ru ? "Телеметрия выкл." : "Telemetry off"));
    ui_face(ui_rect(62,115,1156,465),26,UI_NORMAL);
    centered(85,184,32,1110,on ? WARNING : TAG,on ?
        (ru ? "Доступ по локальной сети включён" : "LAN access is active") :
        (ru ? "Доступ выключен" : "Access is off"));
    centered(85,245,30,1110,TAG,live_requested==2 ?
        (ru ? "Полный тест WarpU" : "Full WarpU test") : live_requested ?
        (ru ? "Просмотр и навигация по меню" : "Inspect and navigate menus") :
        (ru ? "Только просмотр" : "Inspect only"));
    if (on) {
        label(118,326,29,1060,INK,"%s      UDP %u       %u s",live_ip,(unsigned)LIVE_PORT,
              (LIVE_SESSION_MS-(live_now()-live_started)%LIVE_SESSION_MS+999)/1000);
        raw_centered(89,405,36,1102,TAG,live_code());
        paragraph(117,482,25,1040,MUTED,ru ?
            "Код только для вашего компьютера. B скрывает код. Для остановки вернитесь сюда и нажмите Y." :
            "Enter the code only on your computer. B hides the code. Return here and press Y to stop.");
        const struct key_hint keys[]={{"B",ru ? "Скрыть" : "Hide"},{"Y",ru ? "Остановить" : "Stop"}};
        footer(keys,COUNT(keys));
    } else if (live_confirm) {
        paragraph(117,313,25,1040,WARNING,ru ?
            "Разрешить проверки SD, смену настроек и запуски Desktop на этом ПК? Только в доверенной сети." :
            "Allow an SD check, temporary settings and Desktop starts on this paired PC? Use a trusted LAN.");
        raw_centered(103,410,27,1074,TAG,c->address);
        paragraph(117,482,24,1040,INK,ru ?
            "На 10 минут. ZL также разрешит до 12 нажатий X на ПК. Закройте игры." :
            "10 minutes. ZL also allows up to 12 X presses on the PC. Close games first.");
        const struct key_hint keys[]={{"B","Cancel"},{"A",ru ? "Тест" : "Test"},{"ZL",ru ? "Тест + X" : "Test + X"}};
        footer(keys,COUNT(keys));
    } else {
        paragraph(117,322,25,1040,INK,ru ?
            "На 10 минут откроется доступ к состоянию меню и метрикам. Только в доверенной сети. Данные не шифруются." :
            "Share menu state and metrics for 10 minutes. Use a trusted LAN. Data is not encrypted.");
        const char *missing=live_requested==2 ? tune_requirement(c,s) : NULL;
        paragraph(117,445,25,1040,live_failed ? WARNING : MUTED,missing ? missing : live_failed ?
            (ru ? "Запуск не удался. Проверьте локальный IPv4 и маску сети." :
                  "Could not start. Check the console's private IPv4 address and subnet mask.") : live_requested==2 ?
            (ru ? "X покажет запрос разрешения. Кнопка A подтвердит тест на этом компьютере." :
                  "Press X to review permissions, then A to authorize this computer.") : live_requested ?
            (ru ? "С компьютера можно менять черновик. Сохранение и запуск остаются на GamePad." :
                  "Your computer can edit a draft. Apply, save and launch stay on the GamePad.") :
            (ru ? "На компьютере откройте tools/warpu_live.py. Код появится только на GamePad." :
                  "Run tools/warpu_live.py on your computer. The code appears only on the GamePad."));
        const struct key_hint keys[]={{"B","Back"},{"R",ru ? "Режим" : "Mode"},
            {"+",ru ? "Декодер" : "Decoder"},{"Y",ru ? "Телеметрия" : "Telemetry"},{"X",ru ? "Включить" : "Enable"}};
        footer(keys,COUNT(keys));
    }
}

// This is an allowlist of menu transitions. Remote control never feeds VPAD.
// Only a draft opened by the peer can be edited. Local input revokes ownership.
static bool live_action(const char *action)
{
    if (!live_control() || !live_config) return false;
    if (live_qa() && qa.running) return qa_stream_action(action);
    if (!live_server ||
        (state!=STATE_CONNECTED && state!=STATE_DISCONNECTED)) return false;
    PCONFIGURATION c=live_config;
    if (live_qa() && qa_action(action,c)) return true;
    if (page==HOME) {
        if (!strcmp(action,"lab") || !strcmp(action,"settings")) {
            open_settings(live_qa() ? &qa.plan : c,0);
            if (live_qa()) {
                draft_swap=qa.swap;
                draft_touch=qa.mouse;
                draft_slop=qa.slop;
            }
            if (!strcmp(action,"lab")) page=LAB;
        } else if (!strcmp(action,"help") || !strcmp(action,"doctor")) {
            open_help(c,live_server);
            if (!strcmp(action,"doctor")) help_input(c,VPAD_BUTTON_Y);
        } else if (!strcmp(action,"report")) {
            report_view=report_ready() ? SUMMARY_VIEW : TEST_HELP;
            page=REPORT;
        } else if (!strcmp(action,"games") && c->address && *c->address) shelf_open();
        else return false;
        remote_page=dirty=true;
        return true;
    }
    if (!remote_page) return false;
    const struct { const char *name; uint32_t key; } keys[]={
        {"up",VPAD_BUTTON_UP},{"down",VPAD_BUTTON_DOWN},{"l",VPAD_BUTTON_L},{"r",VPAD_BUTTON_R},
        {"left",VPAD_BUTTON_LEFT},{"right",VPAD_BUTTON_RIGHT},{"x",VPAD_BUTTON_X},
        {"y",VPAD_BUTTON_Y},{"b",VPAD_BUTTON_B}
    };
    uint32_t b=0;
    for (int i=0;i<COUNT(keys);i++) if (!strcmp(keys[i].name,action)) b=keys[i].key;
    if (!b) return false;
    switch(page) {
        case OPTIONS:
            if (b==VPAD_BUTTON_Y || ((b&(VPAD_BUTTON_LEFT|VPAD_BUTTON_RIGHT)) &&
                options[row].value==&draft_auto)) return false;
            options_input(c,b);break;
        case LAB:
            if ((lab==F_AUTO || lab==F_PROTOCOL || lab==F_QUIT) &&
                (b&(VPAD_BUTTON_LEFT|VPAD_BUTTON_RIGHT|VPAD_BUTTON_Y))) return false;
            lab_input(c,b);break;
        case PAD_TEST:
            if (b!=VPAD_BUTTON_B) return false;
            page=HOME;break;
        case DOCTOR:
            if (!(b&(VPAD_BUTTON_UP|VPAD_BUTTON_DOWN|VPAD_BUTTON_B))) return false;
            doctor_input(b);break;
        case HELP:
            if (b==VPAD_BUTTON_X) return false;
            help_input(c,b);break;
        case REPORT:
            if (!(b&(VPAD_BUTTON_X|VPAD_BUTTON_Y|VPAD_BUTTON_B))) return false;
            report_input(b);break;
        case GAME_SHELF:
            if (b==VPAD_BUTTON_Y || games.forget || games.waiting || games.connecting) return false;
            shelf_input(c,b);break;
        default: return false;
    }
    if (page==HOME) remote_page=false;
    dirty=true;
    return true;
}

static void live_pump(PCONFIGURATION c,PSERVER_DATA s,bool local_input)
{
    if (!live_active()) return;
    uint32_t now=live_now();
    if (now-live_started>=LIVE_SESSION_MS) { menu_live_shutdown(); dirty=true; return; }
    if (now-live_previous<50u) return;
    if (page==LIVE_VIEW && (now-live_started)/1000!=(live_previous-live_started)/1000) dirty=true;
    live_previous=now;
    static const char *const pages[]={
        [HOME]="home",[OPTIONS]="settings",[ADDRESS]="address",[KEYBOARD]="keyboard",
        [APPS]="apps",[GAME_SHELF]="games",[SWITCH_GAMES]="switch",[SWITCH_SETUP]="switch_setup",
        [COMPUTERS]="computers",[ABOUT]="about",[APPEARANCE]="appearance",[CREDITS]="credits",
        [REPORT]="report",[HELP]="help",[PAD_TEST]="pad_test",[RECOVERY]="recovery",
        [DOCTOR]="doctor",[TUNER]="calibration",[LAB]="lab",[LIVE_VIEW]="live"
    };
    bool menu=s!=NULL, editing=menu && page==LAB;
    const char *screen=menu ? pages[page] : state==STATE_STEAM ? "steam" : "stream";
    int focus=!menu ? -1 : editing ? lab : page==OPTIONS ? row : page==DOCTOR ? doctor_row :
              page==HELP ? (int)help.topic : page==GAME_SHELF ? games.cursor :
              page==REPORT ? (int)report_view : page==TUNER ? tune.goal : -1;
    LabNote note=editing ? lab_note(lab) : (LabNote){0};
    LiveWindow w=menu ? (LiveWindow){0} : metrics_window();
    // key belongs to the compiled setting table. No hostname, label, PIN,
    // error string, application title, configuration text or user input.
    char json[651];
    const TrialResult *last=&qa.result;
    PCONFIGURATION target=live_qa() && !qa.running ? &qa.plan : c;
    // Delivery is optional. Suppress pushes until timing is known and during
    // dropped frames, decoder pressure or telemetry ring overflow. Control
    // requests and the local Stop always remain available.
    bool pressure=!menu && (!w.window || w.drops || w.errors || w.loss ||
        target->stream.fps<=0 || w.fps+2<(unsigned)target->stream.fps ||
        (uint64_t)w.p95_us*(unsigned)target->stream.fps>=900000u);
    // Carry a compact summary over skipped windows. A missing datagram
    // should never be mistaken for a healthy second on the receiver.
    if (live_push_allowed() && pressure && w.window && w.window!=previous_window) {
        ++pressure_windows;
        if (w.p95_us>max_pressure_p95) max_pressure_p95=w.p95_us;
    }
    previous_window=w.window;
    int n=snprintf(json,sizeof json,
        "{\"v\":1,\"ms\":%u,\"screen\":\"%s\",\"control\":%d,\"paired\":%d,"
        "\"warnings\":%d,\"focus\":%d,\"key\":\"%s\",\"value\":%d,\"blocked\":%d,\"note\":%d,"
        "\"target_fps\":%d,\"kbps\":%d,\"trial_s\":%d,\"window\":%u,\"fps\":%u,"
        "\"decode_us\":%u,\"p95_us\":%u,\"draw_us\":%u,\"queue_us\":%u,"
        "\"audio_ms\":%u,\"drops\":%u,\"errors\":%u,\"loss\":%u,"
        "\"qa\":%d,\"owned\":%d,\"sd\":%d,\"link\":%d,\"run\":%d,\"pass\":%d,"
        "\"last_ms\":%u,\"frames\":%u,\"gap50\":%u,\"lost\":%u,\"trims\":%u,\"p95_gap_us\":%u,"
        "\"pressure_windows\":%u,\"max_pressure_p95_us\":%u}",
        (unsigned)(now-live_started),screen ? screen : "other",live_control(),
        s ? (state==STATE_CONNECTED && s->paired) : state==STATE_STREAMING,!!c->warnings,
        focus,editing ? lab_fields[lab].key : "",editing ? *lab_fields[lab].value : 0,
        menu && (editing || page==OPTIONS) ? lab_blocker() : -1,note.blocked ? 2 : !!note.why,
        target->stream.fps,target->stream.bitrate,metrics_trial_progress(),
        (unsigned)w.window,(unsigned)w.fps,(unsigned)w.decode_us,(unsigned)w.p95_us,
        (unsigned)w.draw_us,(unsigned)w.queue_us,(unsigned)w.audio_ms,(unsigned)w.drops,
        (unsigned)w.errors,(unsigned)w.loss,
        live_qa(),qa.running,live_qa() ? qa.sd : doctor_sd,live_qa() ? qa.link : -1,
        qa.runs,tune_steady(last),(unsigned)(last->duration_us/1000),
        (unsigned)last->frames,(unsigned)last->gap50,(unsigned)last->lost,(unsigned)last->trims,(unsigned)last->p95_us,
        (unsigned)pressure_windows,(unsigned)max_pressure_p95);
    live_config=local_input ? NULL : c;
    live_server=s;
    if (n>0 && n<(int)sizeof json) live_worker_step(now,json,live_action,pressure);
    live_config=NULL;
    live_server=NULL;
    if (!live_active()) { menu_live_shutdown(); dirty=true; }
}

void menu_live_stream(PCONFIGURATION c)
{
    if (qa.running) qa.started=true;
    live_pump(c,NULL,false);
}
