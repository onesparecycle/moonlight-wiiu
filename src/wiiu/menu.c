// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu.h"
#include "wiiu.h"
#include <errors.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <vpad/input.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define TAG 0x7CE6D1
#define BASE 0x0B101B
#define CARD 0x172339
#define INK 0xF3F7FF
#define MUTED 0xADBDD5
#define WARNING 0xFFB495
#define HILITE 0x233D50
#define EDGE 0x2F425D

static enum { HOME, OPTIONS, ADDRESS, APPS } page;
static int row, octet[4], cursor, app_count, app_index;
static bool dirty = true, unsaved;
static PAPP_LIST apps;
static CONFIGURATION draft;
extern int autostream, swap_buttons;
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
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    Font_Label(x, y, size, width, color, text);
}

static void header(const char *section)
{
    Font_BeginCanvas();
    Font_Box(0, 0, 1280, 720, 0, BASE);
    // Crescent and two stars. Keep all content inside the TV safe area.
    Font_Box(61, 43, 46, 46, 23, TAG);
    Font_Box(76, 35, 40, 40, 20, BASE);
    Font_Box(99, 46, 9, 9, 4, TAG);
    Font_Box(114, 62, 5, 5, 2, TAG);
    label(137, 79, 37, 300, INK, "Moonlight");
    label(441, 77, 26, 510, MUTED, "%s", section);
    label(1017, 77, 24, 200, MUTED, "Wii U   %s", VERSION_STRING);
    Font_Box(62, 110, 1156, 2, 0, EDGE);
}

static void footer(const char *hint)
{
    Font_Box(62, 615, 1156, 2, 0, EDGE);
    label(64, 668, 27, 1154, INK, "%s", hint);
    Font_EndCanvas();
}

void menu_status(const char *title, const char *detail, bool error)
{
    header("Session");
    label(65, 295, 57, 1152, error ? WARNING : TAG, "%s", title);
    label(65, 371, 34, 1152, INK, "%s", detail ? detail : "");
    footer(error ? "Check your SD card and restart Moonlight." :
                   "Hold HOME for 3 seconds during play to stop streaming.");
    Font_Draw_TVDRC();
    dirty = true;
}

void menu_pair(const char *pin, const char *host)
{
    header("Pair a host");
    label(64, 192, 34, 1152, INK, "Enter this PIN on %s", host);
    for (int i = 0; i < 4; i++) {
        int x = 302 + 174*i;
        Font_Box(x, 245, 152, 187, 20, CARD);
        label(x+39, 384, 120, 110, TAG, "%c", pin[i]);
    }
    label(64, 531, 30, 1152, MUTED, "Open Sunshine on the host and select PIN.");
    footer("Waiting for approval for up to 60 seconds.");
    Font_Draw_TVDRC();
    dirty = true;
}

static void notice(const char *message, bool error)
{
    is_error = error;
    snprintf(message_buffer, sizeof(message_buffer), "%s", message);
    dirty = true;
}

static void save(PCONFIGURATION c)
{
    if (!c->address || !*c->address) {
        notice("Set the host address with Y before saving.", true);
    } else if (config_save_ui(c)) {
        unsaved = false;
        notice("Saved to the SD card.", false);
    } else {
        notice("Save failed. Settings still apply until exit.", true);
    }
}

static void home(PCONFIGURATION c, PSERVER_DATA server)
{
    bool online = state == STATE_CONNECTED;
    bool paired = online && server->paired;
    bool running = paired && server->currentGame;
    const char *action = !c->address ? "Set address" : !online ? "Connect" :
                         !paired ? "Pair host" : running ? "Resume" : "Play";
    const char *route = c->viewonly ? "View only" : !c->dsu ? "Moonlight" :
                        c->dsu_motion ? "DSU + motion" : "DSU";
    char title[64];
    snprintf(title, sizeof(title), "Session   /   %s%s", route, unsaved ? "   *" : "");
    header(title);
    Font_Box(62, 142, 1156, 194, 22, CARD);
    Font_Box(94, 176, 14, 14, 7, paired ? TAG : WARNING);
    label(126, 192, 26, 748, paired ? TAG : WARNING, "%s    /    %s",
          !online ? "Offline" : !paired ? "Pairing required" : "Ready",
          c->address ? c->address : "No host");
    label(92, 281, 58, 739, INK, "%s", running ? "Active session" : c->app);
    Font_Box(843, 193, 340, 92, 46, TAG);
    label(875, 252, 34, 297, BASE, "A    %s", action);

    label(63, 401, 25, 352, MUTED, "Video");
    label(63, 458, 35, 394, INK, "%d x %d   %d fps",
          c->stream.width, c->stream.height, c->stream.fps);
    label(482, 401, 25, 320, MUTED, "H.264 bitrate");
    label(482, 458, 35, 330, INK, "%d kbps", c->stream.bitrate);
    label(854, 401, 25, 330, MUTED, "SD logging");
    label(854, 458, 35, 350, INK, "%s", c->logs == 2 ? "Per frame" :
          c->logs == 1 ? "Summary" : "Off");

    if (message_buffer[0]) {
        label(65, 537, 28, 1150, is_error ? WARNING : TAG, "%s", message_buffer);
    } else {
        label(65, 537, 28, 1150, MUTED, "%s", paired ?
              "Hold HOME for 3 seconds during play to stop streaming." :
              "Start Sunshine on the host and connect both devices to the same network.");
    }
    if (c->warnings > 0)
        label(65, 587, 24, 1150, WARNING, "Config warnings   %d     Check moonlight-ng.conf", c->warnings);
    else if (c->host_count > 1)
        label(65, 587, 24, 1150, TAG, "L / R    Switch host     %d of %d", c->host_index+1, c->host_count);
    footer(paired ? "X   Apps      Y   Address      +   Settings      -   Save      B   Disconnect" :
           online ? "Y   Address      +   Settings      -   Save      B   Disconnect" :
                    "Y   Address      +   Settings      -   Save");
}

static void edit_address(PCONFIGURATION c)
{
    if (!c->address || sscanf(c->address, "%3d.%3d.%3d.%3d", &octet[0], &octet[1], &octet[2], &octet[3]) != 4) {
        octet[0] = 192; octet[1] = 168; octet[2] = 1; octet[3] = 100;
    }
    for (int i = 0; i < 4; i++) if (octet[i] > 255 || octet[i] < 0) octet[i] = 0;
    cursor = 3;
    page = ADDRESS;
}

static void draw_address(void)
{
    header("Host address");
    label(65, 208, 38, 1152, INK, "Enter the host's local IPv4 address");
    for (int i = 0; i < 4; i++) {
        int x = 64 + 296*i;
        Font_Box(x, 269, 260, 151, 19, cursor == i ? TAG : CARD);
        label(x + (octet[i] > 99 ? 61 : octet[i] > 9 ? 85 : 107), 373,
              76, 195, cursor == i ? BASE : INK, "%d", octet[i]);
    }
    label(65, 510, 29, 1146, MUTED, "Left / right selects a number. Up / down changes it by one.");
    label(65, 558, 27, 1146, MUTED, "Use L / R for steps of ten. Press - on the main screen to save.");
    footer("A   Apply and connect       B   Cancel");
}

static void address_input(PCONFIGURATION c, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) page = HOME;
    else if (buttons & VPAD_BUTTON_LEFT) cursor = (cursor+3)%4;
    else if (buttons & VPAD_BUTTON_RIGHT) cursor = (cursor+1)%4;
    else if (buttons & VPAD_BUTTON_UP) octet[cursor] = (octet[cursor]+1)%256;
    else if (buttons & VPAD_BUTTON_DOWN) octet[cursor] = (octet[cursor]+255)%256;
    else if (buttons & VPAD_BUTTON_R) octet[cursor] = (octet[cursor]+10)%256;
    else if (buttons & VPAD_BUTTON_L) octet[cursor] = (octet[cursor]+246)%256;
    else if (buttons & VPAD_BUTTON_A) {
        char address[16];
        snprintf(address, sizeof(address), "%u.%u.%u.%u", (unsigned char)octet[0],
                 (unsigned char)octet[1], (unsigned char)octet[2], (unsigned char)octet[3]);
        char *new_host = strdup(address);
        page = HOME;
        if (!new_host) { notice("Out of memory.", true); return; }
        if (!c->host_count) { c->host_count = 1; c->host_index = 0; }
        strcpy(c->hosts[c->host_index], address);
        free(c->address);
        c->address = new_host;
        unsaved = true;
        notice("", false);
        state = STATE_CONNECTING;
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
static const int bitrate[] = {1000,1500,2000,2500,3000,3500,4000,4500,5000,6000,8000,10000,12000,15000,20000};
static const int packets[] = {1024,1200,1280,1392};
static const int tri[] = {0,1,2};
static const int binary[] = {0,1};
static const int routes[] = {0,1,2,3};
static const char *inputs[] = {"Moonlight", "View only", "DSU", "DSU + motion"};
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
    OPT("Resolution", "854 x 480 matches the GamePad display.", stream.width, widths, "", NULL),
    OPT("Frame rate", "Use 60 for motion or try 30 to reduce decoder load.", stream.fps, rates, "fps", NULL),
    OPT("Video bitrate", "Start near 3500 kbps at 480p60. Raise one step at a time.", stream.bitrate, bitrate, "kbps", NULL),
    OPT("Packet size", "1392 suits wired LAN. Try 1024 on a low MTU link.", stream.packetSize, packets, "bytes", NULL),
    OPT("Performance overlay", "Shows timing statistics during play.", overlay, tri, "", overlay),
    OPT("SD logging", "Per-frame logs use more SD space and may affect timing.", logs, tri, "", logs),
    OPT("Controller polling", "Shorter intervals can improve response and use more CPU.", input_poll_ms, polls, "ms", NULL),
    OPT("Audio buffer", "Use a larger buffer if you hear crackles or gaps.", audio_samples, samples, "samples", NULL),
    OPT("Audio queue limit", "Zero disables the cap. The device may require a higher limit.", audio_queue_ms, queues, "ms", NULL),
    OPT("GamePad only", "Experimental. Skip TV rendering while streaming.", gamepad_only, binary, "", onoff),
    OPT("Latest frame", "Experimental. Present the newest decoded frame first.", latest_frame, binary, "", onoff),
    {"Input route", "DSU shares one pad on a trusted LAN. Motion is experimental.", &draft_route, routes, 4, "", inputs},
    OPT("GamePad rumble", "Experimental. Requires vibration support on the host.", rumble, binary, "", onoff),
    {"Swap A/B and X/Y", "Use Xbox button positions in games. Menus are unchanged.", &draft_swap, binary, 2, "", onoff},
    {"Touch input", "Touchpad is relative. Pointer follows the stylus directly.", &draft_touch, tri, 3, "", touch},
    OPT("Video range", "Request the encoded color range from the host.", stream.colorRange, binary, "", ranges),
    {"Play audio on host", "Ask the host to keep playing audio while streaming.", &draft_audio, binary, 2, "", onoff},
    {"Auto-start", "Start streaming on launch if the selected host is paired.", &draft_auto, binary, 2, "", onoff}
};

static void draw_options(void)
{
    static const char *pages[] = {
        "Settings   /   Stream     1 of 3",
        "Settings   /   Tuning     2 of 3",
        "Settings   /   Controls     3 of 3"
    };
    header(pages[row / 6]);
    for (int i = 0; i < 6; i++) {
        int n = (row / 6) * 6 + i;
        struct option *o = &options[n];
        int value = *o->value;
        int y = 131 + i*65;
        if (row == n) {
            Font_Box(62, y, 1156, 61, 13, HILITE);
            Font_Box(62, y+10, 6, 41, 3, TAG);
            label(770, y+42, 33, 54, TAG, "<");
            label(1160, y+42, 33, 54, TAG, ">");
        }
        label(95, y+41, 31, 660, row == n ? TAG : INK, "%s", o->name);
        if (!n)
            label(845, y+41, 31, 308, INK, "%d x %d", value, draft.stream.height);
        else if (o->labels && value >= 0 && value < o->count)
            label(845, y+41, 31, 308, INK, "%s", o->labels[value]);
        else
            label(845, y+41, 31, 308, INK, "%d %s", value, o->unit);
    }
    label(65, 575, 27, 1150, MUTED, "%s", options[row].help);
    footer("D-pad   Edit      L / R   Page      A   Apply      +   Save      B   Cancel");
}

static void options_input(PCONFIGURATION c, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) page = HOME;
    else if (buttons & (VPAD_BUTTON_A | VPAD_BUTTON_PLUS)) {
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
    menu_free_apps(apps);
    apps = NULL;
    page = HOME;
    dirty = true;
}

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
}

static void draw_apps(void)
{
    header("Applications");
    int i = 0;
    for (PAPP_LIST p = apps; p; p = p->next, i++) {
        if (i/6 != app_index/6) continue;
        int y = 133 + i%6*65;
        if (i == app_index) Font_Box(62, y, 1156, 61, 13, HILITE);
        label(95, y+41, 31, 1085, i == app_index ? TAG : INK, "%s", p->name ? p->name : "(untitled)");
    }
    label(65, 575, 27, 1150, MUTED, "App %d of %d", app_index+1, app_count);
    footer("Up / down   Browse      L / R   Page      A   Select      B   Back");
}

static void apps_input(PCONFIGURATION c, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) menu_close();
    else if (buttons & VPAD_BUTTON_DOWN) app_index = (app_index + 1) % app_count;
    else if (buttons & VPAD_BUTTON_UP) app_index = (app_index + app_count - 1) % app_count;
    else if (buttons & VPAD_BUTTON_L) app_index = app_index > 6 ? app_index-6 : 0;
    else if (buttons & VPAD_BUTTON_R) app_index = app_index+6 < app_count ? app_index+6 : app_count-1;
    else if (buttons & VPAD_BUTTON_A) {
        PAPP_LIST p = apps;
        for (int i = 0; i < app_index; i++) p = p->next;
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

static void home_input(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server, uint32_t buttons)
{
    bool online = state == STATE_CONNECTED;
    if (buttons & VPAD_BUTTON_PLUS) {
        draft = *c;
        draft_route = c->viewonly ? 1 : !c->dsu ? 0 : c->dsu_motion ? 3 : 2;
        draft_audio = draft.localaudio;
        draft_touch = mouse_mode;
        draft_swap = swap_buttons;
        draft_auto = autostream;
        row = 0;
        page = OPTIONS;
    } else if (buttons & VPAD_BUTTON_MINUS) save(c);
    else if (buttons & VPAD_BUTTON_Y) edit_address(c);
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
        if (!c->address) edit_address(c);
        else if (!online) state = STATE_CONNECTING;
        else state = server->paired ? STATE_START_STREAM : STATE_PAIRING;
    }
}

void menu_update(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server)
{
    uint32_t buttons = wiiu_input_buttons_triggered();
    if (buttons) {
        dirty = true;
        switch (page) {
            case HOME: home_input(c, client, server, buttons); break;
            case ADDRESS: address_input(c, buttons); break;
            case APPS: apps_input(c, buttons); break;
            case OPTIONS: options_input(c, buttons); break;
        }
    }
    if (state != STATE_DISCONNECTED && state != STATE_CONNECTED) return;
    if (dirty) {
        switch (page) {
            case HOME: home(c, server); break;
            case ADDRESS: draw_address(); break;
            case APPS: draw_apps(); break;
            case OPTIONS: draw_options(); break;
        }
        dirty = false;
    }
    Font_Draw_TVDRC();
}
