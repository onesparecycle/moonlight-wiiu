// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu.h"
#include "artwork.h"
#include "wake.h"
#include "wiiu.h"
#include <errors.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <vpad/input.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define TAG     0x7AF2DC
#define BASE    0x0B101B
#define CARD    0x17253E
#define INK     0xF5F8FF
#define MUTED   0xB6C7E4
#define WARNING 0xFFC29A
#define HILITE  0x223F57
#define EDGE    0x304462
#define LILAC   0xC4BDFF

static enum { HOME, OPTIONS, ADDRESS, KEYBOARD, APPS } page;
static int row, octet[4], cursor, app_count, app_index;
static bool dirty = true, unsaved;
static char host_text[256];
static int key_row, key_col;
static struct { int x, width; uint32_t button; } footer_targets[6];
static int footer_count;
static PAPP_LIST apps;
static int artwork_page = -1;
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

static void centered(int x, int y, int size, int width, unsigned color, const char *text)
{
    int spare = width - Font_TextWidth(size, text);
    Font_Label(x + (spare > 0 ? spare / 2 : 0), y, size, width, color, text);
}

// Keep the actionable part of a diagnostic visible on the GamePad. The
// connection callbacks sometimes use a newline between problem and remedy.
static void paragraph(int x, int y, int size, int width, unsigned color, const char *text)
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

static void star(int x, int y, int r)
{
    Font_Box(x-r, y-1, r*2, 3, 1, TAG);
    Font_Box(x-1, y-r, 3, r*2, 1, TAG);
    Font_Box(x-3, y-3, 7, 7, 3, TAG);
}

static void header(const char *section)
{
    Font_BeginCanvas();
    Font_Box(0, 0, 1280, 720, 0, BASE);
    Font_Box(62, 42, 48, 48, 24, TAG);
    Font_Box(77, 34, 41, 41, 20, BASE);
    star(105, 53, 8);
    label(132, 79, 37, 220, INK, "Moonlight");
    Font_Box(350, 47, 134, 38, 10, CARD);
    centered(350, 74, 23, 134, TAG, "ULTIMATE");
    Font_Box(516, 48, 2, 36, 0, EDGE);
    label(550, 77, 30, 476, MUTED, "%s", section);
    label(1034, 76, 25, 184, MUTED, "Wii U   %s", VERSION_STRING);
}

struct key_hint { const char *key, *action; };

static uint32_t hint_button(const char *key)
{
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
    Font_Box(62, 614, 1156, 2, 0, EDGE);
    int size = 27, total, key_width[count], text_width[count];
    do {
        total = 0;
        for (int i = 0; i < count; ++i) {
            key_width[i] = Font_TextWidth(size, hints[i].key) + 22;
            if (key_width[i] < 44) key_width[i] = 44;
            text_width[i] = Font_TextWidth(size, hints[i].action);
            total += key_width[i] + 11 + text_width[i];
        }
        if (total + (count-1)*18 <= 1156 || size <= 22) break;
        --size;
    } while (true);
    int gap = count > 1 ? (1156-total)/(count-1) : 0;
    if (gap > 55) gap = 55;
    int x = 62;
    footer_count = count < 6 ? count : 6;
    for (int i = 0; i < count; ++i) {
        if (i < footer_count) { footer_targets[i].x = x; footer_targets[i].width = key_width[i] + 11 + text_width[i]; footer_targets[i].button = hint_button(hints[i].key); }
        bool primary = !strcmp(hints[i].key, "A");
        Font_Box(x, 636, key_width[i], 44, key_width[i] == 44 ? 22 : 11, primary ? TAG : EDGE);
        centered(x, 658+size/3, size, key_width[i], primary ? BASE : INK, hints[i].key);
        x += key_width[i] + 11;
        Font_Label(x, 658+size/3, size, text_width[i], INK, hints[i].action);
        x += text_width[i] + gap;
    }
    Font_EndCanvas();
}

static void caption(const char *hint)
{
    Font_Box(62, 614, 1156, 2, 0, EDGE);
    label(64, 667, 27, 1154, MUTED, "%s", hint);
    Font_EndCanvas();
}

// A layered moonrise drawn once per dirty menu, using the existing CPU canvas.
static void landscape(void)
{
    Font_Box(62, 120, 1156, 250, 24, CARD);
    for (int i = 0; i < 560; ++i) {
        unsigned sky = ((23 + 43*i/560) << 16) | ((37 + 42*i/560) << 8) | (62 + 92*i/560);
        Font_Box(634+i, 120, 1, 250, 0, sky);
    }
    Font_Box(1170, 120, 48, 250, 24, 0x424F9A);
    Font_Box(935, 131, 203, 203, 101, 0x495FA6);
    Font_Box(955, 151, 163, 163, 81, 0x627BCD);
    Font_Box(974, 170, 125, 125, 62, 0xDAE9FF);
    star(839, 190, 9);
    star(1150, 161, 6);
    star(914, 236, 5);
    for (int i = 1; i < 21; ++i) {
        int x = 798 + i*47%386;
        if (x < 934 || x > 1138)
            Font_Box(x, 143+i*31%100, 4, 4, 2, LILAC);
    }
    // Three ridgelines, sampled at 32-pixel intervals.
    static const int ridge[][15] = {
        {370,339,325,298,267,284,275,302,280,256,269,239,214,238,257},
        {370,360,331,323,298,276,258,283,303,310,291,276,282,260,231},
        {370,370,362,352,336,312,318,330,319,296,278,281,307,312,298}
    };
    static const unsigned shades[] = {0x5367AB, 0x304777, 0x1B2C4E};
    for (int i = 0; i < 448; ++i) {
        int bottom = i < 424 ? 370 : 346;
        for (int j = 0; j < COUNT(ridge); ++j) {
            const int *edge = &ridge[j][i/32];
            int top = edge[0] + (edge[1]-edge[0])*(i%32)/32;
            Font_Box(770+i, top, 1, bottom-top, 0, shades[j]);
        }
    }
    Font_Box(1170, 322, 48, 48, 24, shades[2]);
}

void menu_status(const char *title, const char *detail, bool error)
{
    header("Session");
    landscape();
    label(96, 188, 26, 650, error ? WARNING : TAG, "%s", error ? "Needs attention" : "In progress");
    paragraph(94, 265, 46, 695, INK, title);
    paragraph(66, 461, 32, 1146, error ? WARNING : MUTED, detail ? detail : "");
    caption(error ? "Press HOME to exit. Restart after correcting the problem." :
                    "Press B to cancel a pending host request.");
    Font_Draw_TVDRC();
    dirty = true;
}

void menu_pair(const char *pin, const char *host)
{
    header("Pair host");
    centered(62, 194, 40, 1156, INK, "Enter this PIN in Sunshine");
    centered(62, 243, 29, 1156, TAG, host ? host : "");
    for (int i = 0; i < 4; i++) {
        int x = 301 + 174*i;
        Font_Box(x, 286, 156, 179, 20, CARD);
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
    bool host = c->address && *c->address;
    bool steam = !online && host && config_host_protocol(c) == HOST_STEAM;
    const char *name = config_host_name(c);
    const char *action = !host ? "Set address" : steam ? "Start Steam" : !online ? "Connect" :
                         !paired ? "Pair host" : running ? "Resume" : "Play";
    const char *route = c->viewonly ? "View only" : !c->dsu ? (steam ? "Steam" : "Moonlight") :
                        c->dsu_motion ? "DSU + motion" : "DSU";
    const char *status = !host ? "No host" : !online ? "Disconnected" :
                         !paired ? "Pair required" : running ? "In session" : "Ready";
    unsigned tint = paired ? TAG : !online ? MUTED : WARNING;
    char title[80];
    if (c->host_count > 1)
        snprintf(title, sizeof(title), "Host %d of %d%s", c->host_index+1, c->host_count,
                 unsaved ? "    /    Unsaved" : "");
    else snprintf(title, sizeof(title), "Home%s", unsaved ? "    /    Unsaved" : "");
    if (name) snprintf(title, sizeof(title), "%d/%d   %s%s", c->host_index+1, c->host_count,
                       unsaved ? "* " : "", name);
    header(title);
    landscape();
    Font_Box(98, 158, 16, 16, 8, tint);
    label(129, 175, 27, 644, tint, "%s    /    %s", status, host ? c->address : "Set up Sunshine");
    const char *app = steam ? "Steam Remote Play" : running ? "Active session" : !host ? "Add your host" : c->app;
    int size = Font_TextWidth(54, app) > 678 ? 40 : 54;
    label(94, 247, size, 678, INK, "%s", app);
    Font_Box(96, 279, 276, 65, 32, TAG);
    Font_Box(109, 290, 43, 43, 21, BASE);
    centered(109, 321, 27, 43, TAG, "A");
    centered(156, 322, 30, 197, BASE, action);
    if (host) {
        Font_Box(402, 290, 64, 43, 11, EDGE);
        centered(402, 320, 25, 64, INK, "ZR");
        label(479, 320, 25, 296, MUTED, "%s", steam ? "Sunshine" : "Steam (experimental)");
        Font_Box(980, 290, 200, 43, 11, EDGE);
        centered(980, 320, 25, 200, INK, "ZL   Wake");
    }
    label(64, 422, 24, 344, MUTED, "Video");
    label(64, 468, 30, 344, INK, "%d x %d   %d fps",
          c->stream.width, c->stream.height, c->stream.fps);
    label(438, 422, 24, 215, MUTED, "H.264 bitrate");
    label(438, 468, 30, 215, INK, "%d kbps", c->stream.bitrate);
    label(690, 422, 24, 252, MUTED, "Input route");
    label(690, 468, 30, 252, INK, "%s", route);
    label(993, 422, 24, 220, MUTED, "SD logging");
    label(993, 468, 30, 220, INK, "%s", c->logs == 2 ? "Per frame" :
          c->logs == 1 ? "Summary" : "Off");
    Font_Box(412, 405, 2, 65, 0, EDGE);
    Font_Box(664, 405, 2, 65, 0, EDGE);
    Font_Box(967, 405, 2, 65, 0, EDGE);

    const char *hint = !host ? "Start Sunshine on your PC, then press A to enter its local IPv4 address." :
                       steam ? "Experimental. Pair on your computer first. Use ZR to try Sunshine on this host." :
                       !online ? "Start Sunshine and connect both devices to the same network." :
                       !paired ? "Press A to get a PIN, then enter it in Sunshine on your host." :
                       "During play, press L + R + Plus for controls. Hold L + R + Minus to disconnect.";
    bool feedback = message_buffer[0] != 0;
    unsigned color = feedback ? (is_error ? WARNING : TAG) : MUTED;
    // Keep warnings independent of the host switch hint and session errors.
    if (c->warnings > 0) {
        label(65, 512, 24, 1150, WARNING, "Check moonlight-ng.conf   /   %d config warning%s",
              c->warnings, c->warnings == 1 ? "" : "s");
    }
    paragraph(65, c->warnings > 0 ? 551 : 544, 26, 1150, color, feedback ? message_buffer : hint);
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
    if (!c->address || sscanf(c->address, "%3d.%3d.%3d.%3d", &octet[0], &octet[1], &octet[2], &octet[3]) != 4) {
        octet[0] = 192; octet[1] = 168; octet[2] = 1; octet[3] = 100;
    }
    for (int i = 0; i < 4; i++) if (octet[i] > 255 || octet[i] < 0) octet[i] = 0;
    key_row = key_col = 0;
    cursor = 3;
    snprintf(host_text, sizeof(host_text), "%s", c->address ? c->address : "");
    page = ADDRESS;
}

static void draw_address(void)
{
    header("Host address");
    centered(62, 187, 39, 1156, INK, "Enter your host’s local IPv4 address");
    centered(62, 235, 27, 1156, MUTED, "Choose a number with left / right. Change it with up / down.");
    for (int i = 0; i < 4; i++) {
        int x = 64 + 296*i;
        Font_Box(x, 280, 260, 145, 19, cursor == i ? TAG : CARD);
        char value[12];
        snprintf(value, sizeof(value), "%d", octet[i]);
        centered(x, 380, 76, 260, cursor == i ? BASE : INK, value);
        if (i < 3) Font_Box(x+272, 368, 12, 12, 6, MUTED);
        if (cursor == i) Font_Box(x+95, 440, 70, 5, 2, TAG);
    }
    Font_Box(64, 460, 260, 46, 10, EDGE);
    centered(64, 493, 27, 260, INK, "+ 1");
    Font_Box(64, 516, 260, 46, 10, EDGE);
    centered(64, 549, 27, 260, INK, "- 1");
    Font_Box(600, 500, 300, 58, 12, HILITE);
    centered(600, 540, 27, 300, TAG, "X   Keyboard");
    label(930, 538, 23, 280, MUTED, "L / R: -10 / +10");
    const struct key_hint keys[] = {{"A", "Apply and connect"}, {"B", "Cancel"}};
    footer(keys, COUNT(keys));
}

static void apply_host(PCONFIGURATION c, const char *address)
{
    if (!config_valid_host(address)) {
        notice("Enter a valid host name or IPv4 address.", true);
        return;
    }
    char *new_host = strdup(address);
    if (!new_host) { notice("Out of memory.", true); page = HOME; return; }
    if (!c->host_count) { c->host_count = 1; c->host_index = 0; }
    snprintf(c->hosts[c->host_index], sizeof(c->hosts[0]), "%s", address);
    free(c->address);
    c->address = new_host;
    page = HOME;
    unsaved = true;
    notice("", false);
    state = config_host_protocol(c) == HOST_STEAM ? STATE_START_STEAM : STATE_CONNECTING;
}

static const char *keyboard_rows[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm012", ".-3456789"};
static void draw_keyboard(void)
{
    header("Hostname keyboard");
    label(64, 183, 28, 950, INK, "Host name or IPv4 address");
    Font_Box(64, 196, 960, 48, 10, CARD);
    const char *shown = host_text;
    while (*shown && Font_TextWidth(27, shown) > 930) ++shown;
    label(78, 230, 27, 930, INK, "%s", *shown ? shown : " ");
    Font_Box(1050, 196, 168, 48, 10, HILITE);
    centered(1050, 230, 25, 168, TAG, "Clear");
    for (int y=0; y<4; ++y) for (int x=0; keyboard_rows[y][x]; ++x) {
        char key[2] = {keyboard_rows[y][x], 0};
        bool focused = x==key_col && y==key_row;
        Font_Box(64+x*115, 270+y*70, 100, 58, 10, focused ? TAG : CARD);
        centered(64+x*115, 311+y*70, 30, 100, focused ? BASE : INK, key);
    }
    Font_Box(1100, 550, 118, 45, 10, HILITE);
    centered(1100, 582, 22, 118, TAG, "Delete");
    label(65, 584, 23, 1000, is_error ? WARNING : MUTED, "%s", is_error && *message_buffer ? message_buffer : "Tap a key or move with the D-pad and type with X.");
    const struct key_hint keys[] = {{"A", "Apply"}, {"X", "Type"}, {"Y", "Delete"}, {"-", "Clear"}, {"B", "Back"}};
    footer(keys, COUNT(keys));
}

static void keyboard_input(PCONFIGURATION c, uint32_t buttons)
{
    size_t n = strlen(host_text);
    if (buttons & VPAD_BUTTON_B) { page=ADDRESS; notice("",false); return; }
    if (buttons & VPAD_BUTTON_A) { apply_host(c, host_text); return; }
    if (buttons & VPAD_BUTTON_MINUS) *host_text = 0;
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

static void address_input(PCONFIGURATION c, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) page = HOME;
    else if (buttons & VPAD_BUTTON_X) { page=KEYBOARD; notice("",false); }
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
        apply_host(c, address);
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
    OPT("Video range", "Ask the host for full or limited video levels. Check blacks and highlights after changing.", stream.colorRange, binary, "", ranges),
    {"Play audio on host", "Ask the host to keep playing audio while streaming.", &draft_audio, binary, 2, "", onoff},
    {"Auto-start", "Start streaming on launch if the selected host is paired.", &draft_auto, binary, 2, "", onoff}
};

static void focus_row(int y, bool active)
{
    if (active) {
        Font_Box(62, y, 1156, 62, 13, HILITE);
        Font_Box(62, y+10, 7, 42, 3, TAG);
    } else Font_Box(62, y, 1156, 62, 13, CARD);
}

static void draw_options(void)
{
    static const char *pages[] = {
        "Stream    /    1 of 3", "Tuning    /    2 of 3", "Controls    /    3 of 3"
    };
    static const char *routing[] = {
        "Moonlight sends controllers and touch input directly to your host.",
        "Watch without sending any input. Hold HOME to end the stream.",
        "Share one GamePad by DSU on a trusted LAN. Moonlight input is off.",
        "Experimental motion over DSU. Use only on a trusted LAN. Moonlight input is off."
    };
    header(pages[row / 6]);
    for (int i = 0; i < 6; i++) {
        int n = (row / 6) * 6 + i;
        struct option *o = &options[n];
        int value = *o->value;
        int y = 116 + i*68;
        focus_row(y, row == n);
        if (row == n) {
            label(770, y+42, 33, 54, TAG, "<");
            label(1156, y+42, 33, 54, TAG, ">");
        }
        label(95, y+42, 31, 660, row == n ? TAG : INK, "%s", o->name);
        char setting[64];
        if (!n)
            snprintf(setting, sizeof(setting), "%d x %d", value, draft.stream.height);
        else if (o->labels && value >= 0 && value < o->count)
            snprintf(setting, sizeof(setting), "%s", o->labels[value]);
        else
            snprintf(setting, sizeof(setting), "%d %s", value, o->unit);
        centered(815, y+42, 31, 328, row == n ? TAG : INK, setting);
    }
    const char *help = options[row].help;
    if (options[row].value == &draft_route) help = routing[draft_route];
    else if (draft_route && (options[row].value == &draft_touch ||
                             options[row].value == &draft_swap ||
                             options[row].value == &draft.rumble))
        help = "This setting only takes effect when Input route is Moonlight.";
    paragraph(65, 558, 26, 1150, MUTED, help);
    const struct key_hint keys[] = {
        {"D-pad", "Edit"}, {"L/R", "Page"}, {"A", "Apply"}, {"+", "Save"}, {"B", "Cancel"}
    };
    footer(keys, COUNT(keys));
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
    artwork_clear(); artwork_page = -1;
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

static void draw_apps(PCONFIGURATION c)
{
    char title[80];
    snprintf(title, sizeof(title), "App %d of %d", app_index+1, app_count);
    header(title);
    int i = 0;
    for (PAPP_LIST p = apps; p; p = p->next, i++) {
        if (i/6 < app_index/6) continue;
        if (i/6 > app_index/6) break;
        int slot = i%6;
        int x = 62 + (slot%3)*388, y = 116 + (slot/3)*194;
        bool current = p->name && !strcmp(p->name, c->app);
        bool active = i == app_index;
        Font_Box(x, y, 372, 178, 15, active ? HILITE : CARD);
        if (active) Font_Box(x, y+15, 6, 148, 3, TAG);
        const char *name = p->name && *p->name ? p->name : "(untitled)";
        static const unsigned shades[] = {0x306262,0x514575,0x315584,0x784353,0x665234,0x385366};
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
            centered(x+20, y+80, 42, 84, INK, initial);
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
        if (current) label(x+120, y+102, 22, 235, LILAC, "Selected");
        if (active) {
            const char *help = current ? "Already selected. Return home and press A to start streaming." :
                                         "Select an app, then press A on the home screen to stream it.";
            if (Font_TextWidth(25, name) > 235) help = name;
            paragraph(65, 558, 26, 1150, MUTED, help);
        }
    }
    const struct key_hint keys[] = {
        {"D-pad", "Browse"}, {"L/R", "Page"}, {"A", "Select"}, {"B", "Back"}
    };
    footer(keys, COUNT(keys));
}

static void apps_input(PCONFIGURATION c, uint32_t buttons)
{
    if (buttons & VPAD_BUTTON_B) menu_close();
    else if (buttons & VPAD_BUTTON_RIGHT) app_index = (app_index+1)%app_count;
    else if (buttons & VPAD_BUTTON_LEFT) app_index = (app_index+app_count-1)%app_count;
    else if (buttons & VPAD_BUTTON_DOWN)
        app_index = app_index+3 < app_count ? app_index+3 : (app_index+1)%app_count;
    else if (buttons & VPAD_BUTTON_UP)
        app_index = app_index>=3 ? app_index-3 : (app_index+app_count-1)%app_count;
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
        if (!c->address || !*c->address) edit_address(c);
        else if (!online) state = config_host_protocol(c) == HOST_STEAM ? STATE_START_STEAM : STATE_CONNECTING;
        else state = server->paired ? STATE_START_STREAM : STATE_PAIRING;
    }
}

static bool inside(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left+width && y >= top && y < top+height;
}

static uint32_t touch_input(PCONFIGURATION c, int x, int y)
{
    if (y >= 636 && y < 680) {
        for (int i=0; i<footer_count; ++i)
            if (inside(x,y,footer_targets[i].x,636,footer_targets[i].width,44)) {
                uint32_t button = footer_targets[i].button;
                if (button == VPAD_BUTTON_R && x < footer_targets[i].x + footer_targets[i].width/2)
                    button = VPAD_BUTTON_L;
                return button;
            }
        return 0;
    }
    if (page == HOME) {
        if (inside(x,y,96,279,276,65)) return VPAD_BUTTON_A;
        if (c->address && *c->address && inside(x,y,980,290,200,43)) return VPAD_BUTTON_ZL;
        if (c->address && *c->address && inside(x,y,402,280,370,65)) return VPAD_BUTTON_ZR;
    } else if (page == ADDRESS) {
        for (int i=0; i<4; ++i) if (inside(x,y,64+296*i,280,260,145)) { cursor=i; dirty=true; return 0; }
        if (inside(x,y,64,460,260,46)) return VPAD_BUTTON_UP;
        if (inside(x,y,64,516,260,46)) return VPAD_BUTTON_DOWN;
        if (inside(x,y,600,500,300,58)) { page=KEYBOARD; notice("", false); return 0; }
    } else if (page == KEYBOARD) {
        if (inside(x,y,1050,196,168,48)) host_text[0]=0;
        else if (inside(x,y,1100,550,118,45)) { size_t n=strlen(host_text); if (n) host_text[n-1]=0; }
        else for (int r=0; r<4; ++r) for (int k=0; keyboard_rows[r][k]; ++k)
            if (inside(x,y,64+k*115,270+r*70,100,58)) {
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
    } else if (page == APPS) {
        for (int i=0; i<6; ++i) if (inside(x,y,62+(i%3)*388,116+(i/3)*194,372,178)) {
            int next=(app_index/6)*6+i;
            if (next<app_count) { app_index=next; dirty=true; }
            break;
        }
    }
    return 0;
}

void menu_update(PCONFIGURATION c, GS_CLIENT client, PSERVER_DATA server)
{
    uint32_t buttons = wiiu_input_buttons_triggered();
    int touch_x, touch_y;
    if (menu_touch_take(&touch_x, &touch_y)) buttons |= touch_input(c, touch_x, touch_y);
    if (buttons) {
        dirty = true;
        switch (page) {
            case HOME: home_input(c, client, server, buttons); break;
            case ADDRESS: address_input(c, buttons); break;
            case KEYBOARD: keyboard_input(c, buttons); break;
            case APPS: apps_input(c, buttons); break;
            case OPTIONS: options_input(c, buttons); break;
        }
    }
    if (state != STATE_DISCONNECTED && state != STATE_CONNECTED) return;
    if (page == APPS && artwork_page != app_index/6) {
        artwork_page = app_index/6;
        artwork_load_page(apps, artwork_page*6);
    }
    if (dirty) {
        switch (page) {
            case HOME: home(c, server); break;
            case ADDRESS: draw_address(); break;
            case KEYBOARD: draw_keyboard(); break;
            case APPS: draw_apps(c); break;
            case OPTIONS: draw_options(); break;
        }
        dirty = false;
    }
    Font_Draw_TVDRC();
}
