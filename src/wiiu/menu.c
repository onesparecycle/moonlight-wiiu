// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu.h"
#ifdef WARPU_LIVE
#include "live.h"
#include "metrics.h"
#endif
#include "trial.h"
#include "help_cards.h"
#include "artwork.h"
#include "wake.h"
#include "wiiu.h"
#include <errors.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <vpad/input.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#include "locale_ui.h"
#define UI_TXT(s) tr(s)
#include "system_ui.h"
#include "ip_editor.h"
#include "ip_platform.h"
#include "bonjour.h"
#include "pc_view.h"
#include "switch_view.h"
#include "host_key.h"
#include "pair_history.h"
#define TAG (ui_prefs.contrast ? 0x00394A : UI_ACCENT)
#define INK (ui_prefs.contrast ? 0x091923 : UI_INK)
#define MUTED (ui_prefs.contrast ? 0x193946 : UI_MUTED)
#define WARNING (ui_prefs.contrast ? 0x801F00 : UI_WARNING)
#define EDGE (ui_prefs.contrast ? 0x567984 : UI_EDGE)

static enum { HOME, OPTIONS, ADDRESS, KEYBOARD, APPS, GAME_SHELF, SWITCH_GAMES, SWITCH_SETUP, COMPUTERS, ABOUT, APPEARANCE, CREDITS, REPORT, HELP, PAD_TEST, RECOVERY, DOCTOR, TUNER, LAB
#ifdef WARPU_LIVE
    , LIVE_VIEW
#endif
} page;
static Bonjour browser;
static PcList computers;
static bool refresh, searched, adding_host;
static char picked_ip[16], picked_name[256];
static int row, app_count, app_index;
static IpEditor editor;
static const char *saved_hosts[MAX_HOSTS];
static bool dirty = true, unsaved;
static char host_text[256];
static int key_row, key_col;
static struct { int x, width; uint32_t button; } footer_targets[6];
static int footer_count;
static PAPP_LIST apps;
static int artwork_page = -1;
static CONFIGURATION draft;
extern int autostream, swap_buttons, disable_gamepad;
extern mouse_modes mouse_mode;
static int draft_touch, draft_swap, draft_auto, draft_audio, draft_route;

static void label(int x, int y, int size, int width, unsigned color,
                  const char *fmt, ...) __attribute__((format(printf,6,7)));

static void label(int x, int y, int size, int width, unsigned color,
                  const char *fmt, ...)
{
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), strchr(fmt, '%') ? fmt : tr(fmt), ap);
    va_end(ap);
    Font_Label(x, y, size, width, color, text);
}

static void raw_centered(int x, int y, int size, int width, unsigned color, const char *text)
{
    int spare = width - Font_TextWidth(size, text);
    Font_Label(x + (spare > 0 ? spare / 2 : 0), y, size, width, color, text);
}

static void centered(int x, int y, int size, int width, unsigned color, const char *text)
{
    raw_centered(x,y,size,width,color,tr(text));
}

// Keep the actionable part of a diagnostic visible on the GamePad. The
// connection callbacks sometimes use a newline between problem and remedy.
static void raw_paragraph(int x, int y, int size, int width, unsigned color, const char *text)
{
    char line[sizeof(message_buffer)];
    snprintf(line, sizeof(line), "%s", text);
    for (char *p = line; *p; ++p)
        if (*p == '\n' || *p == '\r') *p = ' ';
    size_t fit = Font_Fit(size, width, line);
    if (!fit || !line[fit]) {
        Font_Label(x, y, size, width, color, line);
        return;
    }
    size_t split = fit;
    while (split && line[split] != ' ') --split;
    if (!split) split = fit;
    char saved = line[split];
    line[split] = 0;
    Font_Label(x, y, size, width, color, line);
    line[split] = saved;
    while (line[split] == ' ') ++split;
    Font_Label(x, y + size + 8, size, width, color, line + split);
}

static void paragraph(int x, int y, int size, int width, unsigned color, const char *text)
{
    raw_paragraph(x,y,size,width,color,tr(text));
}

static void header(const char *section)
{
    ui_screen(tr(section));
}

static void menu_action(UiRect r, UiFace face, int size, const char *key, const char *action)
{
    ui_action(r,face,size,tr(key),tr(action));
}

struct key_hint { const char *key, *action; };

static uint32_t hint_button(const char *key)
{
    if (!strcmp(key, "ZR")) return VPAD_BUTTON_ZR;
    if (!strcmp(key, "ZL")) return VPAD_BUTTON_ZL;
    if (!strcmp(key, "R")) return VPAD_BUTTON_R;
    if (!strcmp(key, "A")) return VPAD_BUTTON_A;
    if (!strcmp(key, "B")) return VPAD_BUTTON_B;
    if (!strcmp(key, "X")) return VPAD_BUTTON_X;
    if (!strcmp(key, "Y")) return VPAD_BUTTON_Y;
    if (!strcmp(key, "+")) return VPAD_BUTTON_PLUS;
    if (!strcmp(key, "-")) return VPAD_BUTTON_MINUS;
    if (!strcmp(key, "L/R")) return VPAD_BUTTON_R;
    return 0;
}

static void footer(const struct key_hint *hints, int count)
{
    int size = 27, total, widths[6];
    footer_count = count < 6 ? count : 6;
    if (!footer_count) { Font_EndCanvas(); return; }
    do {
        total = 0;
        for (int i=0; i<footer_count; ++i) {
            int k = Font_TextWidth(size,tr(hints[i].key))+15;
            if (k < size+11) k = size+11;
            widths[i] = k + 32 + Font_TextWidth(size,tr(hints[i].action));
            total += widths[i];
        }
        total += (footer_count-1)*12;
        if (total <= 1156 || size <= 18) break;
        --size;
    } while (true);
    int extra = (1156-total)/footer_count;
    int x = 62;
    for (int i=0; i<footer_count; ++i) {
        int w = widths[i]+extra;
        footer_targets[i].x = x;
        footer_targets[i].width = w;
        footer_targets[i].button = hint_button(hints[i].key);
        UiRect r = ui_rect(x,633,w,65);
        if (!footer_targets[i].button) {
            char text[80];
            snprintf(text,sizeof text,"%s  %s",tr(hints[i].key),tr(hints[i].action));
            ui_center(r,size,MUTED,text);
        } else {
            menu_action(r,!strcmp(hints[i].key,"A") ? UI_SELECTED : UI_NORMAL,
                      size,hints[i].key,hints[i].action);
        }
        x += w+12;
    }
#ifdef WARPU_LIVE
    if (live_active()) {
        Font_Box(0,0,9,720,0,0xCC4300);
        for(int i=0;i<4;i++) label(35,312+i*29,20,23,WARNING,"%c","LIVE"[i]);
    }
#endif
    Font_EndCanvas();
}

static void caption(const char *hint)
{
    ui_center(ui_rect(60,620,1160,90),27,MUTED,tr(hint));
    Font_EndCanvas();
}

// The monitor emblem uses only filled spans, including the screen reflection.
static void monitor(int cx, int cy, unsigned color)
{
    Font_Box(cx-14,cy+35,28,26,4,color);
    Font_Box(cx-55,cy+56,110,10,5,color);
    Font_Box(cx-105,cy-78,210,126,14,color);
    ui_gradient(ui_rect(cx-95,cy-68,190,103),5,0x52B9E6,0xACEDFA);
    for (int j=0; j<46; ++j)
        Font_Box(cx-90,cy-65+j,174-3*j,1,0,ui_mix(0xBCEFFA,0x8EDBFA,j*5));
    Font_Box(cx-10,cy+39,20,4,2,UI_WHITE);
}

static void status_card(const char *title, const char *detail, bool error, const char *hint)
{
    header("Connection");
    ui_face(ui_rect(62,137,1156,422),36,UI_NORMAL);
    monitor(1030,286,error ? WARNING : TAG);
    label(111,210,30,710,error ? WARNING : TAG,"%s",tr(error ? "Needs attention" : "In progress"));
    paragraph(109,285,45,767,INK,title);
    Font_Box(105,393,1070,2,0,EDGE);
    (error ? paragraph : raw_paragraph)(109,456,30,1062,error ? WARNING : MUTED,detail ? detail : "");
    caption(hint);
    Font_Draw_TVDRC();
    dirty = true;
}

void menu_startup(const char *detail)
{
    locale_load();
    if (ui_prefs.ru) {
        status_card("Starting WarpU",tr(detail),false,wiiu_proc_uses_hbl_return()
                    ? VERSION_STRING "    /    Выход в HBL    /    Держите B для возврата настроек"
                    : VERSION_STRING "    /    Выход в меню Wii U    /    Держите B для возврата настроек");
        return;
    }
    status_card("Starting WarpU",detail,false,wiiu_proc_uses_hbl_return()
                ? VERSION_STRING "    /    Homebrew Launcher return    /    Hold B for Recovery"
                : VERSION_STRING "    /    Wii U Menu return    /    Hold B for Recovery");
}

void menu_status(const char *title, const char *detail, bool error)
{
    status_card(title,detail,error,error
                ? "Press HOME to exit. Restart after correcting the problem."
                : "Press B to cancel a pending host request.");
}

void menu_pair(const char *pin, const char *host)
{
    header("Pair host");
    centered(62, 194, 40, 1156, INK, "Enter this PIN in Sunshine");
    raw_centered(62, 243, 29, 1156, TAG, host ? host : "");
    for (int i = 0; i < 4; i++) {
        int x = 301 + 174*i;
        ui_face(ui_rect(x,286,156,179),26,UI_INSET);
        char digit[2] = {pin[i], 0};
        centered(x, 417, 116, 156, INK, digit);
    }
    centered(62, 546, 28, 1156, MUTED, "On your host, open Sunshine and select PIN.");
    caption("Approve on the host within 60 seconds or press B to cancel.");
    Font_Draw_TVDRC();
    dirty = true;
}

static void notice(const char *message, bool error)
{
    is_error = error;
    snprintf(message_buffer, sizeof(message_buffer), "%s", message);
    dirty = true;
}

#include "recovery_view.h"

static void save(PCONFIGURATION c)
{
    if (!c->address || !*c->address) {
        notice("Set the host address with Y before saving.", true);
    } else if (c->recovery) {
        menu_open_recovery();
        rescue_row=4;
    } else if (config_save_ui(c)) {
        unsaved = false;
        notice("Saved to the SD card.", false);
    } else {
        notice("Save failed. Settings still apply until exit.", true);
    }
}

static void about(void)
{
    header(ui_prefs.ru ? "О WarpU    " VERSION_STRING : "About WarpU    " VERSION_STRING);
    ui_face(ui_rect(62,121,1156,465),30,UI_NORMAL);
    label(108,192,42,1060,TAG,"The GamePad was ahead of its time.");
    label(108,250,32,1060,INK,"Your PC can finally catch up.");
    Font_Box(108,285,1062,2,0,EDGE);
    label(108,343,29,1060,INK,"Our mission is best-in-class streaming for the best console.");
    label(108,391,27,1060,MUTED,"The first target is a steady 60 FPS at 854 x 480 on the GamePad.");
    label(108,473,27,1060,INK,"Human-led, AI-assisted. Built with Astra 6.3.");
    label(108,525,25,1060,MUTED,"onesparecycle   /   25 years in software");
#ifdef WARPU_LIVE
    menu_action(ui_rect(956,17,260,54),UI_NORMAL,23,"ZR",live_active() ? "Live ON" : "Live API");
#endif
    const struct key_hint keys[]={{"B","Back"},{"X","Help"},{"Y","Recovery"},{"+","Language"},{"A","Credits"}};
    footer(keys,COUNT(keys));
}

static void credits(void)
{
    static const char *const rows[][2]={
        {"GaryOderNichts","Moonlight Wii U, our starting point"},
        {"Iwan Timmer & Moonlight","Embedded client and streaming libraries"},
        {"LizardByte","Sunshine, the host we target"},
        {"João Gabriel Santos Franco","steamlink-muos, our Steam transport base"},
        {"Mendeln00 & Lichii","Inspiration for our GamePad relay"},
        {"devkitPro & WUT","The toolchain and Wii U APIs"}
    };
    header("Thank you");
    ui_face(ui_rect(62,119,1156,382),28,UI_NORMAL);
    for (int i=0; i<COUNT(rows); ++i) {
        if (i) Font_Box(103,141+i*55,1072,2,0,EDGE);
        label(105,177+i*55,26,430,TAG,"%s",rows[i][0]);
        label(549,177+i*55,26,632,INK,"%s",tr(rows[i][1]));
    }
    centered(62,552,26,1156,MUTED,"GPLv3   /   See CREDITS.md and notices/ for authors and licenses.");
    const struct key_hint keys[]={{"B","Back"},{"A","Home"}};
    footer(keys,COUNT(keys));
}

#include "tune_view.h"

static enum { SUMMARY_VIEW, DETAIL_VIEW, TEST_HELP } report_view;

static bool report_ready(void)
{
    const TrialResult *r=metrics_last_trial();
    return r && r->duration_us;
}

static void report_input(uint32_t buttons)
{
    if (buttons&VPAD_BUTTON_PLUS) { tune_open(); return; }
    if (buttons & VPAD_BUTTON_B) {
        if (report_view==SUMMARY_VIEW || !report_ready()) page=HOME;
        else report_view=SUMMARY_VIEW;
    } else if (report_view!=TEST_HELP) {
        if (buttons & VPAD_BUTTON_Y) report_view=TEST_HELP;
        else if (buttons & VPAD_BUTTON_X)
            report_view=report_view==DETAIL_VIEW ? SUMMARY_VIEW : DETAIL_VIEW;
    }
}

static void report_help(void)
{
    header("Stream test");
    const char *titles[]={"Start a moving scene", "Restart when ready", "Play for 75 seconds"};
    const char *steps[]={
        "In Settings, turn on Summary logs or the overlay. Start a stream.",
        "Press L + R + Plus, release, then press Y in Quick controls.",
        "After 15 s of warmup and 60 s of play, disconnect. Press Left here."
    };
    for (int i=0;i<3;++i) {
        int y=116+i*145;
        ui_face(ui_rect(62,y,1156,128),25,UI_NORMAL);
        Font_Box(94,y+27,74,74,37,0xDBF2F4);
        label(119,y+77,38,46,TAG,"%d",i+1);
        label(202,y+52,34,975,INK,"%s",tr(titles[i]));
        label(202,y+97,27,975,MUTED,"%s",tr(steps[i]));
    }
    centered(62,593,26,1156,TAG,metrics_last_trial() && !report_ready() ?
             "Last stream ended during warmup." : "The first test starts automatically. Y starts a fresh test.");
    const struct key_hint keys[]={{"B","Back"},{"+","Calibrate"}};
    footer(keys,COUNT(keys));
}

static void report_summary(const TrialResult *r)
{
    ui_face(ui_rect(62,115,1156,267),25,UI_NORMAL);
    uint64_t rate=((uint64_t)r->frames*100000000+r->duration_us/2)/r->duration_us;
    if (rate<100000)
        label(103,201,57,396,INK,"%u.%02u FPS",(unsigned)(rate/100),(unsigned)(rate%100));
    else label(103,201,45,396,INK,"Under 1 s");
    bool full=r->duration_us==TRIAL_US;
    label(105,254,31,390,r->lost || !full ? WARNING : TAG,"%s",
          tr(r->lost ? "Data loss" : full ? "Full minute" : "Short run"));
    label(105,306,25,398,MUTED,ui_prefs.ru ? "%u за %u,%01u с" : "%u draws in %u.%01u s",(unsigned)r->frames,
          (unsigned)(r->duration_us/1000000),(unsigned)(r->duration_us/100000%10));
    label(520,175,26,436,INK,"Draws per second");
    label(986,175,24,199,TAG,ui_prefs.ru ? "Цель  %d" : "Target  %d",r->fps);
    unsigned target=r->fps>0 ? (unsigned)r->fps : 60;
    for (int i=0;i<TRIAL_SECONDS;++i) {
        int x=521+i*11;
        unsigned n=r->bins[i], h=n<target ? n*125/target : 125;
        Font_Box(x,204,8,125,4,0xE2E9EB);
        if (i*1000000u>=r->duration_us) continue;
        Font_Box(x,329-(h>4 ? h : 4),8,h>4 ? h : 4,2,n+1<target ? 0xD57C35 : 0x00A7AD);
    }
    label(521,362,23,110,MUTED,"0 s");
    label(819,362,23,115,MUTED,"30 s");
    label(1122,362,23,85,MUTED,"60 s");
    const char *names[]={"Median", "P95", "P99", "Worst gap"};
    const uint32_t v[]={r->p50_us,r->p95_us,r->p99_us,r->worst_us};
    for (int i=0;i<4;i++) {
        char text[32];
        int x=62+i*293;
        ui_face(ui_rect(x,403,277,125),21,UI_NORMAL);
        centered(x,449,25,277,MUTED,names[i]);
        unsigned tenths=(v[i]+50)/100;
        if (i!=3 && (r->frames<2 || r->frames>8193)) strcpy(text,"--");
        else snprintf(text,sizeof text,ui_prefs.ru ? "%u,%u мс" : "%u.%u ms",tenths/10,tenths%10);
        centered(x,501,32,277,i==3 && v[i]>50000 ? WARNING : INK,text);
    }
}

static void report_detail(const TrialResult *r)
{
    ui_face(ui_rect(62,115,557,413),25,UI_NORMAL);
    ui_face(ui_rect(642,115,576,413),25,UI_NORMAL);
    label(105,180,35,460,TAG,"Frame gaps");
    label(685,180,35,480,TAG,"Diagnostics");
    const char *names[]={"Over 33.333 ms","Over 50 ms","Over 100 ms","Draws",
                         "Display drops","Decode errors","Audio trims","Lost samples"};
    const uint32_t values[]={r->gap33,r->gap50,r->gap100,r->frames,
                             r->drops,r->errors,r->trims,r->lost};
    for (int i=0;i<8;i++) {
        int x=105+(i/4)*580, y=255+(i%4)*72;
        Font_Box(x,y-48,466,2,1,EDGE);
        label(x,y,28,270,INK,"%s",tr(names[i]));
        label(x+285,y,27,198,i==7 && r->lost ? WARNING : TAG,"%u",(unsigned)values[i]);
    }
}

static void draw_report(void)
{
    if (report_view==TEST_HELP || !report_ready()) { report_help(); return; }
    const TrialResult *r=metrics_last_trial();
    header("Stream report");
    bool detail=report_view==DETAIL_VIEW;
    if (detail) report_detail(r);
    else report_summary(r);
    label(82,587,26,707,MUTED,ui_prefs.ru ? "Запрос   %d x %d   /   %d FPS   /   %d кбит/с" : "Requested   %d x %d   /   %d FPS   /   %d kbps",
          r->width,r->height,r->fps,r->bitrate);
    label(817,587,26,394,r->sd_error || r->limited ? WARNING : TAG,"%s",
          tr(r->sd_error ? "SD error" : r->limited ? "SD log capped" :
          r->logged ? "Saved to SD" : "In memory only"));
    const struct key_hint keys[]={{"+","Calibrate"},{"X",detail ? "Summary":"Details"},{"Y","How to test"},{"B","Back"}};
    footer(keys,COUNT(keys));
}

static UiRect help_button(bool finder)
{
    return finder ? ui_rect(1008,17,210,54) : ui_rect(973,502,245,65);
}

static void home(PCONFIGURATION c, PSERVER_DATA server)
{
    bool online = state == STATE_CONNECTED;
    bool paired = online && server->paired;
    bool running = paired && server->currentGame;
    bool host = c->address && *c->address;
    bool steam = !online && host && config_host_protocol(c) == HOST_STEAM;
    const char *name = config_host_name(c);
    const char *action = !host ? "Find PC" : steam ? "Start Steam" : !online ? "Connect" :
                         !paired ? "Pair host" : running ? "Resume" : "Play";
    const char *route = c->viewonly ? "View only" : !c->dsu ? (steam ? "Steam" : "Direct") :
                        c->dsu_motion ? "DSU + motion" : "DSU";
    const char *status = !host ? "No host" : !online ? "Disconnected" :
                         !paired ? "Pair required" : running ? "In session" : "Ready";
    unsigned tint = paired ? TAG : !online ? MUTED : WARNING;
    char title[96];
    if (name) snprintf(title,sizeof title,"%d/%d   %s%s",c->host_index+1,c->host_count,
                       unsaved ? "* " : "",name);
    else if (c->host_count > 1)
        snprintf(title,sizeof title,"WarpU    %d / %d%s",c->host_index+1,c->host_count,unsaved ? "   *" : "");
    else snprintf(title,sizeof title,"WarpU%s",unsaved ? tr("    (Unsaved)") : "");
    if (Font_TextWidth(41,title)>660) {
        size_t fit=Font_Fit(41,660-Font_TextWidth(41,"..."),title);
        if (fit>sizeof title-4) fit=sizeof title-4;
        strcpy(title+fit,"...");
    }
    ui_screen(title);
    menu_action(ui_rect(62,17,195,54),UI_NORMAL,23,"Left","Report");
    menu_action(ui_rect(1008,17,210,54),UI_NORMAL,23,"Down","About");
    ui_face(ui_rect(62,117,1156,257),27,UI_NORMAL);
    if (host) {
        menu_action(ui_rect(868,129,308,55),UI_NORMAL,25,"L3","Games");
        menu_action(ui_rect(868,195,308,59),UI_NORMAL,25,"Up","Computers");
    }
    else monitor(1029,211,0x4C8FAB);
    Font_Box(106,159,18,18,9,paired ? 0x37B18B : tint);
    char description[320];
    snprintf(description,sizeof description,"%s    /    %s",tr(status),host ? c->address : tr("Set up Sunshine"));
    pc_text(144,178,28,708,tint,description);
    const char *app = steam ? "Steam Remote Play" : running ? tr("Active session") : !host ? tr("Add your host") : c->app;
    int size = Font_TextWidth(52,app) > 745 ? 39 : 52;
    pc_text(101,245,size,745,INK,app);
    menu_action(ui_rect(96,279,276,65),UI_SELECTED,29,"A",action);
    if (host) {
        if (paired) {
            menu_action(ui_rect(397,279,210,65),UI_NORMAL,25,"ZR","Steam");
            menu_action(switch_home_button(),UI_NORMAL,25,"Right","Switch");
        } else menu_action(ui_rect(402,279,400,65),UI_NORMAL,25,"ZR",steam ? "Sunshine" : "Steam (experimental)");
        menu_action(ui_rect(926,295,208,55),UI_NORMAL,25,"ZL","Wake");
    }
    const int edges[] = {62,412,677,965,1218};
    const char *fields[] = {"Video", "H.264 bitrate", "Input route", "SD logging"};
    char video[48], rate[40];
    snprintf(video,sizeof video,"%d x %d   %d fps",c->stream.width,c->stream.height,c->stream.fps);
    snprintf(rate,sizeof rate,"%d %s",c->stream.bitrate,tr("kbps"));
    const char *values[] = {video,rate,route,c->logs == 2 ? "Per frame" : c->logs == 1 ? "Summary" : "Off"};
    for (int i=0; i<4; ++i) {
        if (i) Font_Box(edges[i],407,2,67,0,EDGE);
        int w = edges[i+1]-edges[i];
        centered(edges[i],423,24,w,MUTED,fields[i]);
        centered(edges[i],466,29,w,TAG,values[i]);
    }
    const char *hint = !host ? "Start Sunshine on your computer. Press A to find it or Y to enter its address." :
                       steam ? "Experimental. Pair on your computer first. Use ZR to try Sunshine on this host." :
                       !online ? "Start Sunshine and connect both devices to the same network." :
                       !paired ? "Press A to get a PIN, then enter it in Sunshine on your host." :
                       running ? "For a Switch game, press Right and resume it there to keep DSU controls." :
                       "During play, press L + R + Plus for controls. Hold L + R + Minus to disconnect.";
    bool feedback = message_buffer[0] != 0;
    unsigned color = feedback ? (is_error ? WARNING : TAG) : MUTED;
    // Keep warnings independent of the host switch hint and session errors.
    if (c->warnings > 0) {
        if (ui_prefs.ru)
            label(65,512,24,1150,WARNING,"Проверьте warpu.conf   /   Предупреждений %d",c->warnings);
        else label(65, 512, 24, 1150, WARNING, "Check warpu.conf   /   %d config warning%s",
              c->warnings, c->warnings == 1 ? "" : "s");
    }
    paragraph(65, c->warnings > 0 ? 551 : 544, 25, 888, color, feedback ? message_buffer :
              c->recovery ? "Temporary mode. Open Settings, then Y for Recovery." : hint);
    menu_action(help_button(false),is_error ? UI_SELECTED : UI_NORMAL,27,"R3","Help");
    centered(965,601,21,260,MUTED,"Press right stick");
    struct key_hint keys[6];
    int n = 0;
    if (paired && !running) keys[n++] = (struct key_hint){"X", "Apps"};
    keys[n++] = (struct key_hint){"Y", "Address"};
    if (c->host_count > 1) keys[n++] = (struct key_hint){"L/R", "Host"};
    keys[n++] = (struct key_hint){"+", "Settings"};
    keys[n++] = (struct key_hint){"-", "Save"};
    if (online) keys[n++] = (struct key_hint){"B", "Disconnect"};
    footer(keys, n);
}

static void edit_address(PCONFIGURATION c)
{
    adding_host=false;
    notice("",false);
    IpNetwork net = {0};
    ip_platform_local(&net);
    int count = 0;
    for (int i=0; i<c->host_count && i<MAX_HOSTS; ++i)
        if (c->hosts[i][0]) saved_hosts[count++]=c->hosts[i];
    ip_editor_open(&editor,c->address,&net,saved_hosts,count);
    key_row = 1; key_col = 0;
    snprintf(host_text,sizeof host_text,"%s",c->address ? c->address : "");
    page = ADDRESS;
}

static void apply_host(PCONFIGURATION c, const char *address)
{
    if (!config_valid_host(address)) {
        notice("Enter a valid host name or IPv4 address.", true);
        return;
    }
    if (adding_host) {
        page=HOME;
        if (!config_add_sunshine(c,address)) {
            notice("Could not add this host. Check the eight profile limit.",true);
            return;
        }
        unsaved=true;
        state=STATE_CONNECTING;
        notice("Press - on Home to save this computer to the SD card.",false);
        return;
    }
    // A suggested host may have its own protocol and credentials. Switching
    // must not replace the address in the old slot. Prefer the active slot
    // if two profiles intentionally share an address.
    int match=-1;
    for (int i=0; i<c->host_count; ++i) {
        if (!host_same(address,c->hosts[i])) continue;
        if (match<0 || i==c->host_index) match=i;
    }
    int target=match>=0 ? match : c->host_index;
    if (c->profiles.sectioned && c->host_count && c->profiles.hosts[target].protocol==HOST_STEAM) {
        uint8_t ip[4];
        if (!ip_parse(address,ip) || ip_classify(&editor.net,ip)!=IP_PRIVATE) {
            notice("Steam profiles need a private IPv4 address. The host was left unchanged.",true);
            page=HOME;
            return;
        }
    }
    if (match>=0) {
        if (!config_select_host(c,match)) { notice("Cannot select this host.",true); page=HOME; return; }
    } else {
        char *new_host = strdup(address);
        if (!new_host) { notice("Out of memory.", true); page = HOME; return; }
        if (!c->host_count) { c->host_count = 1; c->host_index = 0; }
        snprintf(c->hosts[c->host_index], sizeof(c->hosts[0]), "%s", address);
        free(c->address);
        c->address = new_host;
    }
    page = HOME;
    unsaved = true;
    notice("", false);
    state = config_host_protocol(c) == HOST_STEAM ? STATE_START_STEAM : STATE_CONNECTING;
}

static const char *keyboard_rows[] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm._"};
static UiRect keyboard_key(int row_index,int column)
{
    return ui_rect(64+column*116,257+row_index*73,107,63);
}

// Only complete a prefix from configured DNS names. Never issue partial
// queries or claim that a name has resolved before the connection starts.
static const char *saved_name(void)
{
    size_t n=strlen(host_text);
    for (size_t i=0; i<editor.saved_count; ++i) {
        const char *name=editor.saved[i];
        uint8_t ip[4];
        if (strlen(name)>n && !strncasecmp(host_text,name,n) &&
            !ip_parse(name,ip) && config_valid_host(name)) return name;
    }
    return NULL;
}

static void draw_keyboard(void)
{
    header("Host Name");
    ui_face(ui_rect(64,117,960,62),15,UI_INSET);
    const char *shown = host_text;
    while (*shown && Font_TextWidth(30,shown)>916) ++shown;
    label(84,158,30,916,*shown ? INK : MUTED,"%s",*shown ? shown : tr("Host name or IP address"));
    ui_button(ui_rect(1050,117,168,62),UI_NORMAL,25,tr("Clear"));
    const char *name=saved_name();
    if (name) {
        menu_action(ui_rect(64,190,222,54),UI_NORMAL,24,"+","Complete");
        pc_text(304,226,26,906,TAG,name);
    } else {
        label(68,225,25,1140,MUTED,"Name lookup starts when you connect.");
    }
    for (int y=0; y<COUNT(keyboard_rows); ++y) for (int x=0; keyboard_rows[y][x]; ++x) {
        char key[2] = {keyboard_rows[y][x], 0};
        bool focused = x==key_col && y==key_row;
        ui_button(keyboard_key(y,x),focused ? UI_SELECTED : UI_NORMAL,32,key);
    }
    ui_button(keyboard_key(3,9),UI_NORMAL,23,ui_prefs.ru ? "Удал." : "Delete");
    label(65,584,24,1150,is_error ? WARNING : MUTED,"%s",
          tr(is_error && *message_buffer ? message_buffer : "Tap a key or move with the D-pad and type with X."));
    const struct key_hint keys[] = {{"A", "Apply"}, {"X", "Type"}, {"R", ".local"}, {"Y", "Delete"}, {"-", "Clear"}, {"B", "Back"}};
    footer(keys, COUNT(keys));
}

static void keyboard_input(PCONFIGURATION c, uint32_t buttons)
{
    size_t n = strlen(host_text);
    if (buttons & VPAD_BUTTON_B) { page=ADDRESS; notice("",false); return; }
    if (buttons & VPAD_BUTTON_A) {
        uint8_t ip[4];
        if (ip_parse(host_text,ip)) {
            // A typed address must pass the same checks as a wheel entry.
            IpNetwork net=editor.net;
            ip_editor_open(&editor,host_text,&net,saved_hosts,editor.saved_count);
            page=ADDRESS;
            notice("",false);
            if (ip_editor_update(&editor,&(IpInput){.accept=true})!=IP_CONNECT) return;
        }
        apply_host(c,host_text);
        return;
    }
    if (buttons & VPAD_BUTTON_R) {
        if (n && !mdns_local_name(host_text)) {
            const char *suffix=host_text[n-1]=='.' ? "local" : ".local";
            if (n+strlen(suffix)>253) { notice("Host name is too long.",true); return; }
            strcat(host_text,suffix);
        }
        notice("",false);
        return;
    }
    if (buttons & VPAD_BUTTON_PLUS) {
        const char *name=saved_name();
        if (name) snprintf(host_text,sizeof host_text,"%s",name);
        notice("",false);
        return;
    }
    if (buttons & VPAD_BUTTON_MINUS) { *host_text=0; n=0; }
    if ((buttons & VPAD_BUTTON_Y) && n) host_text[n-1] = 0;
    if (buttons & VPAD_BUTTON_UP) key_row = (key_row+3)%4;
    if (buttons & VPAD_BUTTON_DOWN) key_row = (key_row+1)%4;
    int length = (int)strlen(keyboard_rows[key_row]);
    if (key_col >= length) key_col = length - 1;
    if (buttons & VPAD_BUTTON_LEFT) key_col = (key_col + length - 1)%length;
    if (buttons & VPAD_BUTTON_RIGHT) key_col = (key_col + 1)%length;
    if ((buttons & VPAD_BUTTON_X) && n+1 < sizeof(host_text)) {
        host_text[n] = keyboard_rows[key_row][key_col];
        host_text[n+1] = 0;
    }
    notice("",false);
}

static unsigned wheel_buttons(uint32_t buttons)
{
    // Do not feed VPAD stick-emulation pseudo-buttons into the D-pad path.
    return ((buttons & VPAD_BUTTON_UP) ? IP_WHEEL_UP : 0) |
           ((buttons & VPAD_BUTTON_DOWN) ? IP_WHEEL_DOWN : 0) |
           ((buttons & VPAD_BUTTON_LEFT) ? IP_WHEEL_LEFT : 0) |
           ((buttons & VPAD_BUTTON_RIGHT) ? IP_WHEEL_RIGHT : 0) |
           ((buttons & VPAD_BUTTON_L) ? IP_WHEEL_L : 0) |
           ((buttons & VPAD_BUTTON_R) ? IP_WHEEL_R : 0) |
           ((buttons & VPAD_BUTTON_ZL) ? IP_WHEEL_ZL : 0) |
           ((buttons & VPAD_BUTTON_ZR) ? IP_WHEEL_ZR : 0);
}

static void address_input(PCONFIGURATION c, uint32_t buttons, bool tap, int x, int y)
{
    IpPlatformInput p = ip_platform_input();
    IpInput sample = {
        .wheel = {p.ms, wheel_buttons(buttons), wheel_buttons(p.hold), p.stick_x, p.stick_y},
        .fresh = p.fresh || wheel_buttons(buttons), .accept = buttons & VPAD_BUTTON_A,
        .back = buttons & VPAD_BUTTON_B, .keyboard = buttons & VPAD_BUTTON_X,
        .digits = buttons & VPAD_BUTTON_PLUS, .next_hint = buttons & VPAD_BUTTON_Y,
        .tap = tap, .touch_fresh = p.touch_fresh, .touched = p.touched, .valid = p.valid,
        .x = tap ? x : p.x, .y = tap ? y : p.y
    };
    IpResult result = ip_editor_update(&editor,&sample);
    if (result != IP_IDLE) dirty=true;
    switch (result) {
        case IP_CANCEL: page=HOME; break;
        case IP_KEYBOARD: {
            uint8_t old[4];
            if (ip_parse(host_text,old) && (editor.edited || editor.selected>=0))
                ip_format(editor.wheel.octet,host_text);
            page=KEYBOARD;
            notice("",false);
            break;
        }
        case IP_CONNECT: {
            char address[16];
            ip_format(editor.wheel.octet,address);
            apply_host(c,address);
            break;
        }
        default: break;
    }
}

struct option {
    const char *name, *help;
    int *value;
    const int *steps;
    int count;
    const char *unit;
    const char **labels;
};

static const int widths[] = {640,848,854,1280,1920};
static const int heights[] = {360,480,480,720,1080};
static const int rates[] = {30,60};
static const int bitrate[] = {1000,1500,2000,2500,3000,3500,4000,4500,5000,6000,7000,8000,10000,12000,15000,20000};
static const int packets[] = {1024,1200,1280,1392};
static const int tri[] = {0,1,2};
static const int binary[] = {0,1};
static const int routes[] = {0,1,2,3};
static const char *inputs[] = {"Direct", "View only", "DSU", "DSU + motion"};
static const char *ranges[] = {"Limited", "Full"};
static const char *touch[] = {"Touchpad", "Pointer", "Touchscreen"};
static const char *onoff[] = {"Off", "On"};
static const char *overlay[] = {"Off", "Compact", "Detailed"};
static const char *logs[] = {"Off", "Summary", "Per frame"};
static const int polls[] = {2,4,8,12,16};
static const int samples[] = {256,512,1024,2048,4096};
static const int queues[] = {0,20,30,40,60,80,100,150,200,300,500};
#define OPT(name,hint,target,values,unit,labels) \
    { name, hint, &draft.target, values, COUNT(values), unit, labels }

static struct option options[] = {
    OPT("Resolution", "ZL: GamePad 480p60 at 3.5 Mbps. ZR: TV 720p60 at 7 Mbps.", stream.width, widths, "", NULL),
    OPT("Frame rate", "Use 60 for motion or try 30 to reduce decoder load.", stream.fps, rates, "fps", NULL),
    OPT("Video bitrate", "Start near 3500 kbps at 480p60. Raise one step at a time.", stream.bitrate, bitrate, "kbps", NULL),
    OPT("Packet size", "1392 suits wired LAN. Try 1024 on a low MTU link.", stream.packetSize, packets, "bytes", NULL),
    OPT("Performance overlay", "Compact shows live stats. Detailed adds timing information.", overlay, tri, "", overlay),
    OPT("SD logging", "Per-frame logs use more SD space and may affect timing.", logs, tri, "", logs),
    OPT("Controller polling", "Shorter intervals can improve response and use more CPU.", input_poll_ms, polls, "ms", NULL),
    OPT("Audio buffer", "Use a larger buffer if you hear crackles or gaps.", audio_samples, samples, "samples", NULL),
    OPT("Audio queue limit", "Zero disables the cap. The device may require a higher limit.", audio_queue_ms, queues, "ms", NULL),
    OPT("GamePad only", "Experimental. Skip TV rendering while streaming.", gamepad_only, binary, "", onoff),
    OPT("Latest frame", "Experimental. Present the newest decoded frame first.", latest_frame, binary, "", onoff),
    {"Input route", NULL, &draft_route, routes, 4, "", inputs},
    OPT("GamePad rumble", "Experimental. Requires vibration support on the host.", rumble, binary, "", onoff),
    {"Swap A/B and X/Y", "Swap button positions during play. Menu controls stay the same.", &draft_swap, binary, 2, "", onoff},
    {"Touch input", "Touchpad moves the cursor. Pointer clicks under the stylus. Touchscreen sends touch events.", &draft_touch, tri, 3, "", touch},
    OPT("Video range", "Ask Sunshine for full or limited levels. X opens display color settings on Wii U.", stream.colorRange, binary, "", ranges),
    {"Play audio on host", "Ask the host to keep playing audio while streaming.", &draft_audio, binary, 2, "", onoff},
    {"Auto-start", "Start streaming on launch if the selected host is paired.", &draft_auto, binary, 2, "", onoff}
};

#include "lab_view.h"

static void focus_row(int y, bool active)
{
    ui_face(ui_rect(62,y,1156,62),18,active ? UI_SELECTED : UI_NORMAL);
    Font_Box(741,y+10,2,42,0,EDGE);
    ui_chevron(789,y+31,-1,0,active ? TAG : MUTED);
    ui_chevron(1172,y+31,1,0,active ? TAG : MUTED);
}

static void draw_options(void)
{
    static const char *pages[] = {
        "Stream    /    1 of 3", "Tuning    /    2 of 3", "Controls    /    3 of 3"
    };
    static const char *routing[] = {
        "WarpU sends controllers and touch input directly to your host.",
        "Watch without sending any input. Hold HOME to end the stream.",
        "Share one GamePad by DSU on a trusted LAN. Direct input is off.",
        "Experimental motion over DSU. Use only on a trusted LAN. Direct input is off."
    };
    _Static_assert(COUNT(options)==6*COUNT(pages),"Basic settings need six rows per page");
    header(pages[row / 6]);
    menu_action(ui_rect(62,17,260,54),UI_NORMAL,23,"X","Feature lab");
    menu_action(ui_rect(946,17,272,54),UI_NORMAL,23,"Y","Recovery");
    for (int i = 0; i < 6; i++) {
        int n = (row / 6) * 6 + i;
        struct option *o = &options[n];
        int value = *o->value;
        int y = 116 + i*68;
        focus_row(y, row == n);
        label(95, y+42, 31, 660, row == n ? TAG : INK, "%s", tr(o->name));
        char setting[64];
        if (!n)
            snprintf(setting, sizeof(setting), "%d x %d", value, draft.stream.height);
        else if (o->labels && value >= 0 && value < o->count)
            snprintf(setting, sizeof(setting), "%s", o->labels[value]);
        else
            snprintf(setting, sizeof(setting), "%d %s", value, tr(o->unit));
        centered(815, y+42, 31, 328, row == n ? TAG : INK, setting);
    }
    const char *help = options[row].help;
    if (options[row].value == &draft_route) help = routing[draft_route];
    else if (draft_route && (options[row].value == &draft_touch ||
                             options[row].value == &draft_swap ||
                             options[row].value == &draft.rumble))
        help = "This setting only takes effect when Input route is Direct.";
    paragraph(65, 558, 26, 1150, MUTED, help);
    const struct key_hint keys[] = {
        {"D-pad", "Edit"}, {"L/R", "Page"}, {"A", "Apply"}, {"+", "Save"}, {"B", "Cancel"}
    };
    footer(keys, COUNT(keys));
}

static void options_input(PCONFIGURATION c, uint32_t buttons)
{
    if (!row && (buttons==VPAD_BUTTON_ZL || buttons==VPAD_BUTTON_ZR)) {
        bool tv=buttons==VPAD_BUTTON_ZR;
        draft.stream.width=tv ? 1280 : 854;
        draft.stream.height=tv ? 720 : 480;
        draft.stream.fps=60;
        draft.stream.bitrate=tv ? 7000 : 3500;
        draft.gamepad_only=!tv;
    }
    else if (buttons & VPAD_BUTTON_X) {
        if (options[row].value==&draft.stream.colorRange) lab=F_LEVELS;
        page=LAB;
    }
    else if (buttons & VPAD_BUTTON_Y) menu_open_recovery();
    else if (buttons & VPAD_BUTTON_B) page = HOME;
    else if (buttons & (VPAD_BUTTON_A | VPAD_BUTTON_PLUS)) {
        int blocker=lab_blocker();
        if (blocker>=0) { lab=blocker; page=LAB; return; }
        // Seed shared defaults before applying any per-computer draft edits.
        bool changed=config_host_protocol(c)!=(enum host_protocol)draft_protocol;
        if (!config_set_protocol(c,draft_protocol)) {
            page=HOME;
            notice("Cannot change protocol. Check the selected computer.",true);
            return;
        }
        draft.profiles=c->profiles;
        if (changed) state=STATE_DISCONNECTED;
        draft.stream.audioConfiguration=channels[draft_channels];
        draft.quitappafter=draft_quit;
        disable_gamepad=draft_disabled;
        pointer_slop=draft_slop;
        draft.viewonly = draft_route == 1;
        draft.dsu = draft_route >= 2;
        draft.dsu_motion = draft_route == 3;
        draft.localaudio = draft_audio;
        swap_buttons = draft_swap;
        mouse_mode = (mouse_modes)draft_touch;
        autostream = draft_auto;
        *c = draft;
        page = HOME;
        unsaved = true;
        if (buttons & VPAD_BUTTON_PLUS) save(c);
        else notice("Applied for this session. Press - to save.", false);
    } else if (buttons & VPAD_BUTTON_L) row = (row+COUNT(options)-6)%COUNT(options);
    else if (buttons & VPAD_BUTTON_R) row = (row+6)%COUNT(options);
    else if (buttons & VPAD_BUTTON_DOWN) row = (row+1)%COUNT(options);
    else if (buttons & VPAD_BUTTON_UP) row = (row+COUNT(options)-1)%COUNT(options);
    else if (buttons & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT)) {
        struct option *o = &options[row];
        int i = 0;
        if (buttons & VPAD_BUTTON_LEFT) {
            for (i = o->count-1; i >= 0 && o->steps[i] >= *o->value; i--) {}
            if (i < 0) i = o->count-1;
        } else {
            for (i = 0; i < o->count && o->steps[i] <= *o->value; i++) {}
            if (i == o->count) i = 0;
        }
        *o->value = o->steps[i];
        if (!row) draft.stream.height = heights[i];
    }
}

void menu_free_apps(PAPP_LIST list)
{
    while (list) {
        PAPP_LIST next = list->next;
        free(list->name);
        free(list);
        list = next;
    }
}

void menu_close(void)
{
    bonjour_close(&browser);
    refresh=adding_host=false;
    *picked_ip=*picked_name=0;
    menu_free_apps(apps);
    apps = NULL;
    artwork_clear(); artwork_page = -1;
    page = HOME;
    dirty = true;
}

static const char *shelf_pin_hint;
static bool shelf_pinned(const CONFIGURATION *c,const SERVER_DATA *s,PAPP_LIST app);
static PAPP_LIST selected_app(void);

static void open_apps(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server)
{
    menu_status("Fetching apps", c->address, false);
    if (gs_applist(client, server, &apps) != GS_OK || !apps) {
        menu_close();
        notice("No apps available. Check the host's application list.", true);
        return;
    }
    app_count = app_index = 0;
    for (PAPP_LIST p = apps; p; p = p->next, app_count++)
        if (p->name && strcmp(p->name, c->app) == 0) app_index = app_count;
    page = APPS;
    shelf_pin_hint=NULL;
}

static void draw_apps(PCONFIGURATION c,PSERVER_DATA server)
{
    char title[80];
    snprintf(title, sizeof(title), ui_prefs.ru ? "Программа %d из %d" : "App %d of %d", app_index+1, app_count);
    ui_screen(title);
    int i = 0;
    for (PAPP_LIST p = apps; p; p = p->next, i++) {
        if (i/6 < app_index/6) continue;
        if (i/6 > app_index/6) break;
        int slot = i%6;
        int x = 62 + (slot%3)*388, y = 116 + (slot/3)*194;
        bool current = p->name && !strcmp(p->name, c->app);
        bool active = i == app_index;
        ui_face(ui_rect(x,y,372,178),25,active ? UI_SELECTED : UI_NORMAL);
        const char *name = p->name && *p->name ? p->name : "(untitled)";
        static const unsigned shades[] = {0x168D97,0x7763B5,0x3584BA,0xC65363,0xB0752B,0x348C70};
        Font_Box(x+20, y+23, 84, 84, 14, shades[slot]);
        const uint8_t *art = artwork_get(slot);
        if (art) Font_Image(x+20, y+23, 84, 84, art);
        else {
            // Complete first UTF-8 code point, even when the name is non-Latin.
            size_t len=1;
            while (len < 4 && (name[len] & 0xC0)==0x80) ++len;
            char initial[5]={0};
            memcpy(initial,name,len);
            if ((unsigned char)initial[0] <= 32 || !p->name || !*p->name) strcpy(initial,"?");
            centered(x+20, y+80, 42, 84, UI_WHITE, initial);
        }
        char short_name[256];
        snprintf(short_name, sizeof(short_name), "%s", name);
        size_t fit = Font_Fit(25, 235, short_name);
        if (short_name[fit]) {
            fit = Font_Fit(25, 210, short_name);
            short_name[fit] = 0;
            strncat(short_name, "...", sizeof(short_name)-strlen(short_name)-1);
        }
        label(x+120, y+62, 25, 235, active ? TAG : INK, "%s", short_name);
        bool pin=shelf_pinned(c,server,p);
        if (current || pin)
            label(x+120,y+102,22,235,TAG,"%s",tr(current && pin ? "Selected / Pinned" : current ? "Selected" : "Pinned"));
        if (active) {
            const char *help = current ? "Already selected. Return home and press A to start streaming." :
                                         "Select an app, then press A on the home screen to stream it.";
            if (Font_TextWidth(25, name) > 235) help = name;
            if (shelf_pin_hint) help=shelf_pin_hint;
            (help==name ? raw_paragraph : paragraph)(65, 558, 26, 1150, MUTED, help);
        }
    }
    const struct key_hint keys[] = {
        {"D-pad", "Browse"}, {"L/R", "Page"},
        {"Y",shelf_pinned(c,server,selected_app()) ? "Unpin" : "Pin"}, {"A", "Select"}, {"B", "Back"}
    };
    footer(keys, COUNT(keys));
}

#define SWITCH_PREFIX "Switch - "
static SwitchLaunch pending_switch;
static bool switch_motion;
static char switch_endpoint[40];

bool menu_take_switch(SwitchLaunch *out)
{
    if (!pending_switch.id) return false;
    *out=pending_switch;
    pending_switch=(SwitchLaunch){0};
    return true;
}

static PAPP_LIST selected_app(void)
{
    PAPP_LIST p=apps;
    for (int i=0; p && i<app_index; ++i) p=p->next;
    return p;
}

static bool switch_entry(PAPP_LIST p)
{
    if (p->id<=0 || !p->name || strncmp(p->name,SWITCH_PREFIX,sizeof SWITCH_PREFIX-1) ||
        strlen(p->name)>=sizeof pending_switch.name) return false;
    const char *name=p->name+sizeof SWITCH_PREFIX-1;
    if (!*name || *name==' ') return false;
    for (const unsigned char *s=(const unsigned char *)name; *s; ++s)
        if (*s<32 || *s==127) return false;
    return true;
}

static void open_switch(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server)
{
    bool reload=page==SWITCH_GAMES || page==SWITCH_SETUP;
    int previous=reload && selected_app() ? selected_app()->id : 0;
    if (!reload) switch_motion=c->dsu && c->dsu_motion;
    menu_close();
    menu_status("Loading Switch games",c->address,false);
    if (gs_applist(client,server,&apps)!=GS_OK) {
        menu_close();
        notice("Cannot load Switch games. Check Sunshine and reconnect.",true);
        return;
    }
    IpNetwork net={0};
    if (ip_platform_local(&net) && ip_classify(NULL,net.local)==IP_PRIVATE) {
        char ip[16];
        ip_format(net.local,ip);
        snprintf(switch_endpoint,sizeof switch_endpoint,"%s:26760",ip);
    } else strcpy(switch_endpoint,"Wii U IPv4 on port 26760");
    app_count=app_index=0;
    // Keep ownership and the original Sunshine artwork IDs. The generic
    // app picker always fetches a new, unfiltered list on its next visit.
    for (PAPP_LIST *link=&apps; *link;) {
        PAPP_LIST p=*link;
        if (!switch_entry(p)) {
            *link=p->next;
            p->next=NULL;
            menu_free_apps(p);
            continue;
        }
        if (p->id==(server->currentGame ? server->currentGame : previous) ||
            (!server->currentGame && !previous && !strcmp(p->name,c->app))) app_index=app_count;
        ++app_count;
        link=&p->next;
    }
    page=SWITCH_GAMES;
    notice("",false);
}

static const char *switch_blocked(PCONFIGURATION c, PSERVER_DATA server, PAPP_LIST p)
{
    uint8_t ip[4];
    if (c->viewonly) return "View only is on. Choose Direct in Settings before using Switch.";
    if (disable_gamepad) return "Enable the GamePad in warpu.conf before using Switch.";
    if (c->stream.streamingRemotely==STREAM_CFG_REMOTE || !server->serverInfo.address ||
        !ip_parse(server->serverInfo.address,ip) || ip_classify(NULL,ip)!=IP_PRIVATE)
        return "Switch needs a private LAN address. Check the host IP and remote setting.";
    if (server->currentGame && p && p->id!=server->currentGame)
        return "Another app is active. End it on the computer, then reconnect.";
    return NULL;
}

static void draw_switch(PCONFIGURATION c, PSERVER_DATA server)
{
    bool setup=page==SWITCH_SETUP || !apps;
    header(page==SWITCH_SETUP ? "Switch setup" : "Switch games");
    char status[96];
    snprintf(status,sizeof status,"DSU   /   %s   /   %s",switch_endpoint,
             tr(switch_motion ? "Motion on (test)" : "Motion off"));
    pc_text(66,141,25,815,TAG,status);
    if (setup) {
        pc_text(884,141,25,330,MUTED,tr(!apps ? "No games found" : "Controller setup"));
        switch_steps(switch_endpoint);
        paragraph(66,546,25,1144,MUTED,"Use a trusted local network. The computer runs the game. Your saved Desktop settings stay unchanged.");
        const struct key_hint keys[]={{"X","Refresh"},{"+","Motion"},{"B","Back"}};
        footer(keys,COUNT(keys));
        return;
    }
    label(953,141,25,260,MUTED,ui_prefs.ru ? "Игра %d из %d" : "Game %d of %d",app_index+1,app_count);
    int i=0;
    for (PAPP_LIST p=apps; p; p=p->next,++i) {
        if (i/6<app_index/6) continue;
        if (i/6>app_index/6) break;
        switch_draw_tile(i%6,p->name+sizeof SWITCH_PREFIX-1,p->id,i==app_index,p->id==server->currentGame);
    }
    PAPP_LIST p=selected_app();
    const char *blocked=switch_blocked(c,server,p);
    pc_text(66,535,32,1140,INK,p->name+sizeof SWITCH_PREFIX-1);
    pc_text(66,582,24,1152,blocked ? WARNING : MUTED,tr(blocked ? blocked :
            "Lichii on your PC   /   Buttons, sticks and touch over DSU   /   L + R + Plus for controls"));
    struct key_hint keys[6]={{"L/R","Page"},{"X","Refresh"},{"Y","Setup"},{"+","Motion"},{"B","Back"}};
    int n=5;
    if (!blocked) keys[n++]=(struct key_hint){"A",server->currentGame ? "Resume" : "Play"};
    footer(keys,n);
}

static void move_app(uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_RIGHT) app_index = (app_index+1)%app_count;
    else if (buttons & VPAD_BUTTON_LEFT) app_index = (app_index+app_count-1)%app_count;
    else if (buttons & VPAD_BUTTON_DOWN)
        app_index = app_index+3 < app_count ? app_index+3 : (app_index+1)%app_count;
    else if (buttons & VPAD_BUTTON_UP)
        app_index = app_index>=3 ? app_index-3 : (app_index+app_count-1)%app_count;
    else if (buttons & VPAD_BUTTON_L) app_index = app_index > 6 ? app_index-6 : 0;
    else if (buttons & VPAD_BUTTON_R) app_index = app_index+6 < app_count ? app_index+6 : app_count-1;
}

static void switch_input(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) {
        if (page==SWITCH_SETUP) page=SWITCH_GAMES;
        else menu_close();
    } else if (buttons & VPAD_BUTTON_X) open_switch(c,client,server);
    else if (buttons & VPAD_BUTTON_PLUS) switch_motion=!switch_motion;
    else if (page==SWITCH_SETUP || !apps) return;
    else if (buttons & VPAD_BUTTON_Y) page=SWITCH_SETUP;
    else if (buttons & VPAD_BUTTON_A) {
        PAPP_LIST p=selected_app();
        if (!p || switch_blocked(c,server,p)) return;
        pending_switch.id=p->id;
        strcpy(pending_switch.name,p->name);
        pending_switch.motion=switch_motion;
        menu_close();
        state=STATE_START_STREAM;
    } else move_app(buttons);
}

#include "shelf_view.h"

static void apps_input(PCONFIGURATION c, PSERVER_DATA server, uint32_t buttons)
{
    shelf_pin_hint=NULL;
    if (buttons & VPAD_BUTTON_B) menu_close();
    else if (buttons & VPAD_BUTTON_Y) shelf_pin_app(c,server,selected_app());
    else if (!(buttons & VPAD_BUTTON_A)) move_app(buttons);
    else {
        PAPP_LIST p = selected_app();
        if (!p->name || !*p->name || strlen(p->name) > 255 || strpbrk(p->name, "\r\n")) {
            notice("Invalid app title. Rename the app on the host.", true);
        } else {
            char *title = strdup(p->name);
            if (title) {
                free(c->app);
                c->app = title;
                unsaved = true;
                notice("Selected. Press A to stream or - to save.", false);
            } else notice("Out of memory.", true);
        }
        menu_close();
    }
}

static void rebuild_computers(PCONFIGURATION c)
{
    _Static_assert(MAX_HOSTS==PC_SLOTS,"Host storage and list must agree");
    PcSaved saved[MAX_HOSTS];
    for (int i=0; i<c->host_count; ++i) {
        const struct host_profile *h=&c->profiles.hosts[i];
        bool steam=c->profiles.sectioned && h->protocol==HOST_STEAM;
        saved[i]=(PcSaved){c->hosts[i],c->profiles.sectioned ? h->name : "",
                          steam,!steam && pair_history_seen(c->hosts[i])};
    }
    pc_list_update(&computers,saved,c->host_count,browser.hosts,browser.count);
    for (int i=0; i<computers.count; ++i) {
        PcRow *p=&computers.rows[i];
        if (p->slot<0) p->paired=pair_history_seen(p->host);
    }
    dirty=true;
}

void menu_open_hosts(PCONFIGURATION c)
{
    bonjour_close(&browser);
    browser.count=0;
    browser.failed=false;
    refresh=c->auto_discover;
    searched=false;
    memset(&computers,0,sizeof computers);
    rebuild_computers(c);
    if (c->host_index>=0 && c->host_index<computers.count) computers.selected=c->host_index;
    page=COMPUTERS;
    notice("",false);
}

static void poll_computers(PCONFIGURATION c)
{
    uint32_t now=ip_platform_input().ms;
    if (refresh) {
        IpNetwork net={0};
        ip_platform_local(&net);
        refresh=false;
        searched=true;
        bonjour_open(&browser,&net,NULL,now);
        rebuild_computers(c);
    } else if (bonjour_poll(&browser,now)) rebuild_computers(c);
}

// A selection consumes its advertised endpoint only once. Reconnects always
// look up the saved name again, even if the socket closed just before the tap.
bool menu_take_endpoint(const char *address,char out[16])
{
    bool valid=*picked_ip && host_same(address,picked_name);
    if (valid) strcpy(out,picked_ip);
    *picked_ip=*picked_name=0;
    return valid;
}

static void draw_computers(PCONFIGURATION c,PSERVER_DATA server)
{
    int n=computers.count,first=computers.selected/PC_PAGE*PC_PAGE;
    header("WarpU    Computers");
    menu_action(help_button(true),browser.failed || (!browser.active && !n) || is_error ?
              UI_SELECTED : UI_NORMAL,23,"R3","Help");
    const char *status=browser.active ? "Looking for Sunshine on this network..." :
                       browser.failed ? "Bonjour unavailable. Try X again or enter an address with Y." :
                       browser.count ? "Choose a computer, then press A to connect." :
                       !searched ? "Press X to look for Sunshine on this network." :
                       "No nearby computers found. Try X again or use Y for manual setup.";
    bool feedback=message_buffer[0]!=0;
    pc_text(68,138,25,960,(feedback ? is_error : browser.failed) ? WARNING : MUTED,
            tr(feedback ? message_buffer : status));
    if (n) {
        label(1082,138,24,130,TAG,"%d / %d",computers.selected+1,n);
        for (int i=first; i<first+PC_PAGE && i<n; ++i) {
            const PcRow *p=&computers.rows[i];
            bool online=state==STATE_CONNECTED && p->slot>=0 && p->slot==c->host_index;
            pc_draw_row(i-first,p,i==computers.selected,online,online && server->paired);
        }
    } else {
        ui_face(ui_rect(62,170,1156,394),33,UI_NORMAL);
        monitor(640,291,browser.failed ? MUTED : 0x4C8FAB);
        centered(86,431,37,1108,INK,browser.active ? "Finding your computer" : "Add a computer");
        centered(86,488,27,1108,MUTED,"Run Sunshine on a computer connected to the same home network.");
        centered(86,536,24,1108,TAG,"First time? Tap Help or press the right stick for setup.");
    }
    struct key_hint keys[6]={{"B","Back"},{"Y","Manual"},{"X","Refresh"}};
    int k=3;
    if (n>PC_PAGE) keys[k++]=(struct key_hint){"L/R","Page"};
    if (n && computers.rows[computers.selected].slot>=0) keys[k++]=(struct key_hint){"ZL","Wake"};
    if (n) keys[k++]=(struct key_hint){"A","Connect"};
    footer(keys,k);
}

static struct {
    enum HelpTopic topic;
    int origin;
    bool rescan;
    enum wiiu_link link;
    IpNetwork net;
    char address[16];
    const char *button;
    int x,y;
} help;

static void check_link(void)
{
    // This local probe never contacts a host. Do it only on entry or X,
    // outside discovery and gameplay. A valid socket cannot prove reachability.
    help.link=wiiu_link_check();
    help.net=(IpNetwork){0};
    help.address[0]=0;
    if (help.link!=LINK_NO_IP && ip_platform_local(&help.net))
        ip_format(help.net.local,help.address);
}

static enum HelpTopic help_suggestion(PCONFIGURATION c,PSERVER_DATA server)
{
    // Preserve the actual error for Back. Text routing is a hint only and
    // must never execute a command or change configuration on its own.
    if (is_error) {
        const char *s=message_buffer;
        if (strstr(s,"Save failed") || strstr(s,"SD card")) return H_SD;
        if (strstr(s,"Network")) return H_NET;
        if (strstr(s,"Switch") && !strstr(s,"Pair")) return H_DSU;
        if (strstr(s,"DSU")) return H_DSU;
        if (strstr(s,"Steam")) return H_STEAM;
        if (strstr(s,"PIN") || strstr(s,"pairing") || strstr(s,"Pair")) return H_PAIR;
        if (strstr(s,"Controller")) return H_CONTROLS;
        if (strstr(s,"video") || strstr(s,"Video") || strstr(s,"protected") ||
            strstr(s,"Stream startup") || strstr(s,"H.264") || strstr(s,"Launch") ||
            strstr(s,"app") || strstr(s,"App")) return H_VIDEO;
    }
    if (help.link!=LINK_OK) return H_NET;
    if (is_error) return H_HOST;
    if (page==COMPUTERS)
        return browser.active && !computers.count ? H_START : H_HOST;
    if (!c->address || !*c->address) return H_START;
    const TrialResult *r=metrics_last_trial();
    if (c->warnings || (r && r->sd_error)) return H_SD;
    if (state==STATE_CONNECTED && !server->paired) return H_PAIR;
    if (disable_gamepad || c->viewonly) return H_CONTROLS;
    if (c->dsu) return H_DSU;
    if (state==STATE_CONNECTED || (r && r->frames)) return H_CONTROLS;
    return config_host_protocol(c)==HOST_STEAM ? H_STEAM : H_HOST;
}

static void open_help(PCONFIGURATION c,PSERVER_DATA server)
{
    check_link();
    help.origin=page;
    help.topic=help_suggestion(c,server);
    help.rescan=page==COMPUTERS && (browser.active || refresh);
    if (page==COMPUTERS) bonjour_close(&browser);
    page=HELP;
}

static const HelpSteps *current_steps(PCONFIGURATION c)
{
    if (help.topic==H_START && wiiu_proc_uses_hbl_return()) return &help_start_hbl;
    if (help.topic==H_NET) {
        if (help.link==LINK_NO_IP) return &help_no_ip;
        if (help.link==LINK_NO_SOCKET)
            return wiiu_proc_uses_hbl_return() ? &help_socket_hbl : &help_socket;
        if (help.link==LINK_LOCAL_ONLY) return &help_linklocal;
    }
    if (help.topic==H_HOST && help.origin!=COMPUTERS && c->address &&
        *help.address && !strcmp(help.address,c->address)) return &help_self;
    if (help.topic==H_CONTROLS || help.topic==H_DSU) {
        if (disable_gamepad) return &help_disabled;
        if (c->viewonly) return &help_viewonly;
    }
    return &help_steps[help.topic];
}

static UiRect help_tile(int i)
{
    return ui_rect(62,157+(i%HELP_ROWS)*64,310,55);
}

static void draw_help(PCONFIGURATION c)
{
    const HelpSteps *steps=current_steps(c);
    int base=help.topic/HELP_ROWS*HELP_ROWS;
    header("Help");
    label(64,55,24,413,TAG,"Wii U   %s",*help.address ? help.address : tr("No local IP"));
    const char *status=help.link==LINK_OK ? "Local check OK" :
                       help.link==LINK_NO_SOCKET ? "Socket unavailable" :
                       help.link==LINK_LOCAL_ONLY ? "Link-local address" : "No IP address";
    centered(910,55,23,308,help.link==LINK_OK ? TAG : WARNING,status);
    label(79,140,24,300,MUTED,"%s",tr(base ? "2 / 2   Devices" : "1 / 2   First checks"));
    for (int i=base;i<base+HELP_ROWS;i++) {
        UiRect tile=help_tile(i);
        bool active=(int)help.topic==i;
        ui_face(tile,17,active ? UI_SELECTED : UI_NORMAL);
        label(tile.x+23,tile.y+37,25,247,active ? TAG : INK,"%s",tr(help_cards[i].name));
        if (active) ui_chevron(tile.x+280,tile.y+27,1,0,TAG);
    }
    ui_face(ui_rect(393,116,825,480),26,UI_NORMAL);
    label(432,180,34,746,TAG,"%s",tr(steps->heading));
    Font_Box(432,208,742,2,1,EDGE);
    for (int i=0;i<3;i++) {
        int y=239+i*118;
        Font_Box(430,y+6,53,53,26,0xDBF2F4);
        label(447,y+43,29,39,TAG,"%d",i+1);
        for (int k=0;k<2;k++)
            label(503,y+24+38*k,25,690,INK,"%s",tr(steps->step[i][k]));
    }
    const char *action=help_cards[help.topic].action;
    if (steps==&help_disabled) action="Enable pad";
    else if (help.topic==H_HOST && help.origin!=COMPUTERS && c->address && *c->address)
        action="Edit address";
    const struct key_hint keys[]={{"B","Back"},{"L/R","Page"},{"X","Check network"},{"Y","Doctor"},{"A",action}};
    footer(keys,COUNT(keys));
}

static void open_settings(PCONFIGURATION c,int start_row)
{
    draft = *c;
    lab_begin(c);
    draft_route = c->viewonly ? 1 : !c->dsu ? 0 : c->dsu_motion ? 3 : 2;
    draft_audio = draft.localaudio;
    draft_touch = mouse_mode;
    draft_swap = swap_buttons;
    draft_auto = autostream;
    row = start_row;
    page = OPTIONS;
}

#include "doctor_view.h"
#include "locale_view.h"

static void help_input(PCONFIGURATION c,uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) {
        page=help.origin;
        if (page==COMPUTERS && help.rescan) refresh=true;
    } else if (buttons & VPAD_BUTTON_Y) {
        doctor_row=0;
        doctor_sd=0;
        page=DOCTOR;
    } else if (buttons & VPAD_BUTTON_X) {
        check_link();
        help.topic=H_NET;
    } else if (buttons & (VPAD_BUTTON_L|VPAD_BUTTON_R)) {
        help.topic=help.topic<H_WINDOWS ? H_WINDOWS : H_START;
    } else if (buttons & (VPAD_BUTTON_LEFT|VPAD_BUTTON_RIGHT)) {
        help.topic=(help.topic+HELP_ROWS)%H_COUNT;
    } else if (buttons & VPAD_BUTTON_DOWN) help.topic=(help.topic+1)%H_COUNT;
    else if (buttons & VPAD_BUTTON_UP) help.topic=(help.topic+H_COUNT-1)%H_COUNT;
    else if (buttons & VPAD_BUTTON_A) {
        // The menu owns the stopped input worker. Respect View only and
        // DSU, and let the existing explicit Save action persist the change.
        if (current_steps(c)==&help_disabled) {
            disable_gamepad=0;
            unsaved=true;
            notice("GamePad enabled. The input route is unchanged. Press - to save.",false);
            return;
        }
        if (help.topic==H_TEST) {
            help.button=NULL;
            help.x=help.y=-1;
            page=PAD_TEST;
            return;
        }
        menu_close();
        switch (help.topic) {
            case H_START:
            case H_NET:
                menu_open_hosts(c);
                refresh=true;
                break;
            case H_HOST:
                edit_address(c);
                adding_host=help.origin==COMPUTERS;
                break;
            case H_PAIR:
            case H_STEAM: break;
            case H_VIDEO: open_settings(c,0); break;
            case H_CONTROLS:
            case H_WINDOWS:
            case H_MAC:
            case H_DSU: open_settings(c,11); break;
            case H_TOUCH: open_settings(c,14); break;
            case H_SOUND: open_settings(c,7); break;
            case H_SD: open_settings(c,5); break;
            default: break;
        }
    }
}

static UiRect pad_test_area(void) { return ui_rect(62,212,655,361); }

static void pad_test_input(uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) { page=HELP; return; }
    static const struct { uint32_t mask; const char *name; } buttons_seen[]={
        {VPAD_BUTTON_A,"A"},{VPAD_BUTTON_X,"X"},{VPAD_BUTTON_Y,"Y"},
        {VPAD_BUTTON_UP,"Up"},{VPAD_BUTTON_DOWN,"Down"},
        {VPAD_BUTTON_LEFT,"Left"},{VPAD_BUTTON_RIGHT,"Right"},
        {VPAD_BUTTON_L,"L"},{VPAD_BUTTON_R,"R"},
        {VPAD_BUTTON_ZL,"ZL"},{VPAD_BUTTON_ZR,"ZR"},
        {VPAD_BUTTON_PLUS,"Plus"},{VPAD_BUTTON_MINUS,"Minus"},
        {VPAD_BUTTON_STICK_L,"L3"},{VPAD_BUTTON_STICK_R,"R3"}
    };
    for (int i=0;i<COUNT(buttons_seen);i++) if (buttons & buttons_seen[i].mask) {
        help.button=buttons_seen[i].name;
        break;
    }
}

static void pad_test_draw(void)
{
    header("Local pad test");
    centered(62,164,29,1156,INK,"Press a button or tap the grid. This test stays on the Wii U.");
    UiRect r=pad_test_area();
    ui_face(r,24,UI_INSET);
    for (int x=125;x<703;x+=66) Font_Box(x,231,2,320,0,0xCFDADD);
    for (int y=260;y<555;y+=66) Font_Box(80,y,619,2,0,0xCFDADD);
    if (help.x<0) centered(r.x,408,32,r.w,TAG,"Tap here");
    else {
        Font_Box(help.x-21,help.y-21,42,42,21,0x00A7AD);
        Font_Box(help.x-13,help.y-13,26,26,13,UI_WHITE);
        Font_Box(help.x-7,help.y-7,14,14,7,TAG);
    }
    ui_face(ui_rect(747,212,471,361),24,UI_NORMAL);
    centered(747,277,25,471,MUTED,"Last button");
    centered(747,352,51,471,TAG,help.button ? help.button : "--");
    Font_Box(785,389,395,2,0,EDGE);
    centered(747,451,25,471,MUTED,"Last tap");
    char text[32]="--";
    if (help.x>=0) snprintf(text,sizeof text,"%d, %d",help.x,help.y);
    centered(747,518,42,471,TAG,text);
    const struct key_hint keys[]={{"B","Back"}};
    footer(keys,COUNT(keys));
}

static void computers_input(PCONFIGURATION c,uint32_t buttons)
{
    int n=computers.count;
    if (buttons & VPAD_BUTTON_B) {
        menu_close();
        notice("",false);
    } else if (buttons & VPAD_BUTTON_Y) {
        menu_close();
        edit_address(c);
        adding_host=true;
    } else if (buttons & VPAD_BUTTON_X) {
        refresh=true;
        notice("",false);
    } else if (n) {
        PcRow *p=&computers.rows[computers.selected];
        if (buttons & VPAD_BUTTON_ZL) {
            if (p->slot<0) { notice("Connect first so WarpU can learn the wake address.",true); return; }
            WakeResult result=wake_send(p->host);
            if (result==WAKE_SENT) notice("Wake packet sent. Give the computer a moment, then press X.",false);
            else if (result==WAKE_UNKNOWN) notice("Connect once before using Wake for this host.",true);
            else notice("Unable to send the wake packet.",true);
        } else if (buttons & VPAD_BUTTON_A) {
            if (p->ip[0] && p->port!=SUNSHINE_HTTP_PORT) {
                notice("Custom ports are unsupported. Use Sunshine's default port on the PC.",true);
                return;
            }
            if (p->slot<0 && c->host_count==MAX_HOSTS) {
                notice("All eight slots are full. Edit a host from Home with Y.",true);
                return;
            }
            bool changed=p->slot<0 || p->slot!=c->host_index;
            if (changed && !(p->slot<0 ? config_add_sunshine(c,p->host) : config_select_host(c,p->slot))) {
                notice("Cannot select this computer. Try a manual address.",true);
                return;
            }
            if (changed) unsaved=true;
            menu_close();
            // If the chooser sat idle, ask for a fresh A record instead.
            if (*p->ip && !p->steam && ip_platform_input().ms-browser.started_ms<10000u) {
                strcpy(picked_ip,p->ip);
                strcpy(picked_name,p->host);
            }
            notice(changed ? "Press - on Home to save this computer to the SD card." : "",false);
            state=p->steam ? STATE_START_STEAM : STATE_CONNECTING;
        } else {
            int i=computers.selected;
            if (buttons & VPAD_BUTTON_DOWN) i=(i+1)%n;
            else if (buttons & VPAD_BUTTON_UP) i=(i+n-1)%n;
            else if (buttons & (VPAD_BUTTON_L|VPAD_BUTTON_LEFT)) i=i>=PC_PAGE ? i-PC_PAGE : 0;
            else if (buttons & (VPAD_BUTTON_R|VPAD_BUTTON_RIGHT)) i=i+PC_PAGE<n ? i+PC_PAGE : n-1;
            computers.selected=i;
            notice("",false);
        }
    }
}

static void home_input(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server, uint32_t buttons)
{
    bool online = state == STATE_CONNECTED;
    if ((buttons & VPAD_BUTTON_STICK_L) && c->address && *c->address) shelf_open();
    else if (buttons & VPAD_BUTTON_UP) menu_open_hosts(c);
    else if (buttons & VPAD_BUTTON_DOWN) page=ABOUT;
    else if (buttons & VPAD_BUTTON_LEFT) {
        report_view=report_ready() ? SUMMARY_VIEW : TEST_HELP;
        page=REPORT;
    }
    else if (buttons & VPAD_BUTTON_PLUS) {
        open_settings(c,0);
    } else if ((buttons & VPAD_BUTTON_ZL) && c->address && *c->address) {
        WakeResult result = wake_send(c->address);
        if (result == WAKE_SENT) notice("Wake packet sent on the local network.", false);
        else if (result == WAKE_UNKNOWN) notice("Connect once before using Wake for this host.", true);
        else notice("Unable to send the wake packet.", true);
    } else if ((buttons & VPAD_BUTTON_ZR) && c->address && *c->address) {
        notice("", false);
        state = !online && config_host_protocol(c) == HOST_STEAM ? STATE_CONNECTING : STATE_START_STEAM;
    } else if (buttons & VPAD_BUTTON_MINUS) save(c);
    else if (buttons & VPAD_BUTTON_Y) edit_address(c);
    else if ((buttons & VPAD_BUTTON_RIGHT) && online && server->paired) open_switch(c,client,server);
    else if (buttons & VPAD_BUTTON_X && online && server->paired) {
        if (server->currentGame) notice("End the active session on the host before switching apps.", true);
        else open_apps(c, client, server);
    } else if (buttons & VPAD_BUTTON_B && online) {
        notice("", false);
        state = STATE_DISCONNECTED;
    } else if ((buttons & (VPAD_BUTTON_L | VPAD_BUTTON_R)) && c->host_count > 1) {
        int dir = (buttons & VPAD_BUTTON_R) ? 1 : -1;
        int index = (c->host_index + c->host_count + dir) % c->host_count;
        if (config_select_host(c, index)) {
            state = STATE_DISCONNECTED;
            unsaved = true;
            notice("Host selected. Press A to connect.", false);
        } else notice("Cannot select this host.", true);
    } else if (buttons & VPAD_BUTTON_A) {
        notice("", false);
        if (!c->address || !*c->address) menu_open_hosts(c);
        else if (!online) state = config_host_protocol(c) == HOST_STEAM ? STATE_START_STEAM : STATE_CONNECTING;
        else state = server->paired ? STATE_START_STREAM : STATE_PAIRING;
    }
}

static bool inside(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left+width && y >= top && y < top+height;
}

static uint32_t touch_input(PCONFIGURATION c, PSERVER_DATA server, int x, int y)
{
    if (y >= 633 && y < 698) {
        for (int i=0; i<footer_count; ++i)
            if (inside(x,y,footer_targets[i].x,633,footer_targets[i].width,65)) {
                uint32_t button = footer_targets[i].button;
                if (button == VPAD_BUTTON_R && page != KEYBOARD && x < footer_targets[i].x + footer_targets[i].width/2)
                    button = VPAD_BUTTON_L;
                return button;
            }
        return 0;
    }
    if ((page==HOME || page==COMPUTERS) && ui_hit(help_button(page==COMPUTERS),x,y))
        return VPAD_BUTTON_STICK_R;
    if (page==LAB) return lab_tap(x,y);
    if (page==OPTIONS && inside(x,y,62,17,260,54)) return VPAD_BUTTON_X;
#ifdef WARPU_LIVE
    if (page==ABOUT && inside(x,y,956,17,260,54)) return VPAD_BUTTON_ZR;
#endif
    if (page==APPEARANCE) return appearance_tap(x,y);
    if (page==DOCTOR && action_touch(x,y,5,&doctor_row)) return 0;
    if (page==RECOVERY && action_touch(x,y,5,&rescue_row)) {
        rescue_message=NULL;
        rescue_confirm=false;
        return 0;
    }
    if (page==OPTIONS && inside(x,y,946,17,272,54)) return VPAD_BUTTON_Y;
    if (page==HELP) {
        int first=help.topic/HELP_ROWS*HELP_ROWS;
        for (int i=first;i<first+HELP_ROWS;i++) if (ui_hit(help_tile(i),x,y)) {
            help.topic=i;
            dirty=true;
            break;
        }
    } else if (page==PAD_TEST) {
        if (ui_hit(pad_test_area(),x,y)) { help.x=x; help.y=y; dirty=true; }
    } else if (page == COMPUTERS) {
        int first=computers.selected/PC_PAGE*PC_PAGE;
        for (int i=0; i<PC_PAGE && first+i<computers.count; ++i)
            if (ui_hit(pc_tile(i),x,y)) { computers.selected=first+i; notice("",false); break; }
    } else if (page == HOME) {
        if (inside(x,y,62,17,195,54)) return VPAD_BUTTON_LEFT;
        if (inside(x,y,1008,17,210,54)) return VPAD_BUTTON_DOWN;
        if (c->address && *c->address && inside(x,y,868,129,308,55)) return VPAD_BUTTON_STICK_L;
        if (c->address && *c->address && inside(x,y,868,195,308,59)) return VPAD_BUTTON_UP;
        if (inside(x,y,96,279,276,65)) return VPAD_BUTTON_A;
        if (c->address && *c->address && inside(x,y,926,295,208,55)) return VPAD_BUTTON_ZL;
        if (state==STATE_CONNECTED && server->paired) {
            if (ui_hit(switch_home_button(),x,y)) return VPAD_BUTTON_RIGHT;
            if (inside(x,y,397,279,210,65)) return VPAD_BUTTON_ZR;
        } else if (c->address && *c->address && inside(x,y,402,279,400,65)) return VPAD_BUTTON_ZR;
    } else if (page == KEYBOARD) {
        if (inside(x,y,1050,117,168,62)) return VPAD_BUTTON_MINUS;
        if (saved_name() && inside(x,y,64,190,222,54)) return VPAD_BUTTON_PLUS;
        if (ui_hit(keyboard_key(3,9),x,y)) return VPAD_BUTTON_Y;
        for (int r=0; r<COUNT(keyboard_rows); ++r) for (int k=0; keyboard_rows[r][k]; ++k)
            if (ui_hit(keyboard_key(r,k),x,y)) {
                key_row=r; key_col=k; return VPAD_BUTTON_X;
            }
        notice("", false);
    } else if (page == OPTIONS) {
        for (int i=0; i<6; ++i) if (inside(x,y,62,116+i*68,1156,62)) {
            row=(row/6)*6+i;
            dirty=true;
            if (x>=1100) return VPAD_BUTTON_RIGHT;
            if (x>=760 && x<815) return VPAD_BUTTON_LEFT;
            break;
        }
    } else if (page == SWITCH_GAMES) {
        for (int i=0;i<6;++i) if (ui_hit(switch_tile(i),x,y)) {
            int next=app_index/6*6+i;
            if (next<app_count) { app_index=next; dirty=true; }
            break;
        }
    } else if (page == GAME_SHELF) {
        shelf_tap(x,y);
    } else if (page == APPS) {
        shelf_pin_hint=NULL;
        for (int i=0; i<6; ++i) if (inside(x,y,62+(i%3)*388,116+(i/3)*194,372,178)) {
            int next=(app_index/6)*6+i;
            if (next<app_count) { app_index=next; dirty=true; }
            break;
        }
    }
    return 0;
}

#ifdef WARPU_LIVE
#include "decoder_view.h"
#include "live_view.h"
#endif

void menu_update(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server)
{
    locale_load();
    uint32_t buttons = wiiu_input_buttons_triggered();
    int x=0, y=0;
    bool tap = menu_touch_take(&x,&y);
#ifdef WARPU_LIVE
    if (decoder_page) {
        if (tap && !bench.running) buttons |= touch_input(c,server,x,y);
        decoder_update(buttons);
        return;
    }
    // A real button or touch always wins. It also takes back draft ownership.
    if (buttons || tap) {
        // The GamePad can always take back control. A QA draft must never
        // flow into a physical Save, even if input arrives mid-transaction.
        if (live_qa() && page!=LIVE_VIEW && page!=ABOUT &&
            !(page==HOME && (buttons==VPAD_BUTTON_DOWN || (tap && inside(x,y,946,17,272,54))))) {
            bool discard=remote_page && (page==LAB || page==OPTIONS);
            menu_live_shutdown();
            if (discard) { buttons=0; tap=false; }
        }
        remote_page=false;
    }
    live_pump(c,server,buttons || tap);
#endif
    if (page == ADDRESS) {
        address_input(c,buttons,tap,x,y);
    } else {
        if (tap) buttons |= touch_input(c,server,x,y);
        if (buttons) {
            dirty = true;
            if (((page==HOME || page==COMPUTERS) && (buttons & VPAD_BUTTON_STICK_R)) ||
                (page==COMPUTERS && (buttons & VPAD_BUTTON_ZR)) ||
                (page==ABOUT && (buttons & VPAD_BUTTON_X))) open_help(c,server);
            else switch (page) {
                case TUNER: tune_input(c,server,buttons); break;
                case LAB: lab_input(c,buttons); break;
                case DOCTOR: doctor_input(buttons); break;
                case RECOVERY: recovery_input(c,buttons); break;
                case HELP: help_input(c,buttons); break;
                case PAD_TEST: pad_test_input(buttons); break;
#ifdef WARPU_LIVE
                case LIVE_VIEW: live_input(c,server,buttons); break;
#endif
                case APPEARANCE: appearance_input(buttons); break;
                case ABOUT:
#ifdef WARPU_LIVE
                    if (buttons & VPAD_BUTTON_ZR) { live_enter(); break; }
#endif
                    if (buttons & VPAD_BUTTON_PLUS) appearance_open();
                    else if (buttons & VPAD_BUTTON_B) page=HOME;
                    else if (buttons & VPAD_BUTTON_Y) menu_open_recovery();
                    else if (buttons & VPAD_BUTTON_A) page=CREDITS;
                    break;
                case CREDITS:
                    if (buttons & VPAD_BUTTON_B) page=ABOUT;
                    else if (buttons & VPAD_BUTTON_A) page=HOME;
                    break;
                case COMPUTERS: computers_input(c,buttons); break;
                case REPORT: report_input(buttons); break;
                case HOME: home_input(c, client, server, buttons); break;
                case KEYBOARD: keyboard_input(c, buttons); break;
                case SWITCH_GAMES:
                case SWITCH_SETUP: switch_input(c,client,server,buttons); break;
                case APPS: apps_input(c, server, buttons); break;
                case GAME_SHELF: shelf_input(c,buttons); break;
                case OPTIONS: options_input(c, buttons); break;
                case ADDRESS: break; // Address consumes held stick and touch samples above.
            }
        }
    }
    shelf_poll();
    if (state != STATE_DISCONNECTED && state != STATE_CONNECTED) return;
    // Dispatch to the last rendered rows before accepting network updates.
    if (page == COMPUTERS) poll_computers(c);
    if ((page == APPS || page == SWITCH_GAMES) && apps && artwork_page != app_index/6) {
        artwork_page = app_index/6;
        artwork_load_page(apps, artwork_page*6);
    }
    if (dirty) {
        switch (page) {
            case TUNER: tune_draw(c,server); break;
            case LAB: lab_draw(); break;
            case DOCTOR: doctor_draw(c,server); break;
            case RECOVERY: recovery_draw(c); break;
            case HELP: draw_help(c); break;
            case PAD_TEST: pad_test_draw(); break;
            case ABOUT: about(); break;
#ifdef WARPU_LIVE
            case LIVE_VIEW: live_draw(c,server); break;
#endif
            case APPEARANCE: appearance_draw(); break;
            case CREDITS: credits(); break;
            case COMPUTERS: draw_computers(c,server); break;
            case REPORT: draw_report(); break;
            case HOME: home(c, server); break;
            case ADDRESS: ip_editor_draw_localized(&editor,tr); break;
            case KEYBOARD: draw_keyboard(); break;
            case SWITCH_GAMES:
            case SWITCH_SETUP: draw_switch(c,server); break;
            case APPS: draw_apps(c,server); break;
            case GAME_SHELF: shelf_draw(c,server); break;
            case OPTIONS: draw_options(); break;
        }
        dirty = false;
    }
#ifdef WARPU_LIVE
    if (page==LIVE_VIEW && live_active()) { Font_Draw_DRConly(); return; }
#endif
    Font_Draw_TVDRC();
}
