#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the real input update and quick controls without a Wii U SDK."""

import os
import re
import shlex
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
CLIENT = ROOT / "src/wiiu"
REGIONS = [
    ("typedef struct {\n  uint64_t home, chord;", "// Assign player numbers"),
    ("static void relay_poll(", "void wiiu_input_init("),
    ("static sl_session *steam_owner;", "uint32_t wiiu_input_num_controllers("),
]

HOST = r'''
#include "config.h"
#include "dsu_server.h"
#include "font.h"
#include "quick.h"
#include <assert.h>
#include "trial.h"
int metrics_trial_progress(void) {return TRIAL_OFF;}
void metrics_restart_trial(void) {assert(!"unexpected restart");}
#include "steam_pad.h"
#include <assert.h>
#include <string.h>

struct sl_session { int unused; };
static sl_session steam;
static struct { bool viewonly, rumble; } media_config;
static int disable_gamepad, swap_buttons, state;
int pointer_slop;
static mouse_modes mouse_mode = MOUSE_MODE_ABSOLUTE;
static char lastTouched;
static uint64_t touchDownMillis, now;
static bool relay, relay_motion, fresh;
static uint64_t relay_fresh_us;
static VPADStatus pad;
static struct {
    unsigned pads, active_pads, pointer, active_pointer, external_reads;
    unsigned steam, active_steam, dsu, active_dsu, dsu_resets;
} seen;

#define STATE_STOP_STREAM 7
static uint64_t millis(void) { return now; }
static uint64_t metrics_us(void) { return now * 1000; }
#define metrics_input(fresh) ((void)(fresh))
#define metrics_event(key, value) ((void)(value))
#define update_rumble() assert(!"rumble not expected")
#define refresh_slots() ((void)nextProbe) /* The fixture keeps its attachments stable. */
#define handleRelativeTouch(touch) assert(!"absolute pointer required by the fixture")

static int VPADRead(int channel, VPADStatus *out, int count, VPADReadError *error) {
    assert(channel == 0 && count == 1);
    if (!fresh) return 0;
    *out = pad;
    *error = VPAD_READ_SUCCESS;
    return 1;
}

static int KPADReadEx(KPADChan channel, KPADStatus *out, int count, KPADError *error) {
    assert((channel == 0 || channel == 2) && count == 1);
    ++seen.external_reads;
    *out = (KPADStatus){.extensionType = WPAD_EXT_PRO_CONTROLLER,
        .pro = {.hold = WPAD_PRO_BUTTON_A, .rightStick = {.x = 0.5f}}};
    *error = KPAD_ERROR_OK;
    return 1;
}

static int captured_flags;
int LiSendMultiControllerEvent(short slot, short mask, int buttons, uint8_t lt, uint8_t rt,
                               short lx, short ly, short rx, short ry) {
    assert(slot >= 0 && slot < 4 && (mask & (1u << slot)));
    if (!slot) captured_flags=buttons;
    seen.pads |= 1u << slot;
    if (buttons || lt || rt || lx || ly || rx || ry) seen.active_pads |= 1u << slot;
    return 0;
}

static void wiiu_direct_touch(mouse_modes mode, int slop, bool contact, bool valid, int x, int y) {
    assert(mode == MOUSE_MODE_ABSOLUTE && slop == 0);
    assert(contact ? valid && x == 600 && y == 200 : !valid && !x && !y);
    ++seen.pointer;
    seen.active_pointer += contact;
}

void session_set_gamepad(sl_session *owner, const sl_gamepad *report) {
    assert(owner == &steam);
    ++seen.steam;
    bool active = report->buttons != 0;
    for (unsigned i = 0; i < sizeof report->axes / sizeof *report->axes; ++i)
        active |= report->axes[i] != 0;
    seen.active_steam += active;
}

static void dsu_pad_reset(void) { ++seen.dsu_resets; }

static void dsu_pad_sample(DsuSample *out, const VPADStatus *sample, bool motion) {
    assert(!motion && sample->leftStick.x == 0.5f && sample->tpNormal.touched);
    *out = (DsuSample){.lx = 192, .ly = 64, .rx = 192, .ry = 64, .touching = true};
}

enum DsuStatus dsu_status(void) { assert(!"input must not query the display"); return DSU_INACTIVE; }
void dsu_tick(const DsuSample *sample, uint64_t time) {
    assert(time == metrics_us() && sample);
    ++seen.dsu;
    seen.active_dsu += sample->buttons || sample->home || sample->touching ||
        sample->lx != 128 || sample->ly != 128 || sample->rx != 128 || sample->ry != 128;
}

void Font_BeginCanvas(void) { assert(!"input must not draw"); }
void Font_EndCanvas(void) { assert(!"input must not draw"); }
void Font_Box(int x, int y, int w, int h, int r, uint32_t color) {
    (void)x; (void)y; (void)w; (void)h; (void)r; (void)color;
    assert(!"input must not draw");
}
void Font_Label(int x, int y, int size, int width, uint32_t color, const char *text) {
    (void)x; (void)y; (void)size; (void)width; (void)color; (void)text;
    assert(!"input must not draw");
}

#include "client.inc"

enum route { MOONLIGHT, STEAM, DSU, STEAM_DSU, VIEW_ONLY, STEAM_VIEW_ONLY };

static void setup(enum route route) {
    bool use_steam = route == STEAM || route == STEAM_DSU || route == STEAM_VIEW_ONLY;
    relay = route == DSU || route == STEAM_DSU;
    media_config.viewonly = relay || route == VIEW_ONLY || route == STEAM_VIEW_ONLY;
    wiiu_steam_input(use_steam ? &steam : NULL);
    quick_reset(use_steam, true);
    activeMask = 7;
    kpadSlot[0] = 1;
    kpadSlot[1] = -1;
    kpadSlot[2] = 2;
    kpadSlot[3] = -1;
    memset(snapshots, 0, sizeof snapshots);
    pad_live = false;
}

static void poll(bool has_sample, uint32_t hold, uint32_t trigger) {
    memset(&seen, 0, sizeof seen);
    now += 60; /* Keep neutral refreshes observable without reaching the 100 ms timeout. */
    fresh = has_sample;
    pad = (VPADStatus){.hold = hold, .trigger = trigger, .leftStick = {.x = 0.5f, .y = 0.5f},
        .rightStick = {.x = 0.5f}, .tpNormal = {.touched = 1, .validity = VPAD_VALID, .x = 600, .y = 200}};
    wiiu_input_update();
}

static void active(enum route route) {
    assert(seen.active_pads == (route == MOONLIGHT ? 7u : 0u));
    assert(seen.active_pointer == (route == MOONLIGHT));
    assert(seen.active_steam == (route == STEAM));
    assert(seen.active_dsu == (route == DSU || route == STEAM_DSU));
}

static void neutral(enum route route, bool opening) {
    unsigned pads = route == MOONLIGHT ? 7u : 0u;
    bool pointer = route == MOONLIGHT;
    bool steam_route = route == STEAM;
    bool dsu_route = route == DSU || route == STEAM_DSU;
    assert(!seen.active_pads && !seen.active_pointer && !seen.active_steam && !seen.active_dsu);
    assert(!seen.external_reads);
    assert(!(seen.pads & ~pads) && (pointer || !seen.pointer));
    assert((steam_route || !seen.steam) && (dsu_route || !seen.dsu));
    if (opening) {
        assert(seen.pads == pads && seen.pointer == pointer);
        assert(seen.steam == steam_route && seen.dsu == dsu_route);
        assert(seen.dsu_resets == seen.dsu);
    }
    if (route == MOONLIGHT) assert(!lastTouched && !touchDownMillis);
    if (route == STEAM) assert(!steam_fresh);
}

static void exercise(enum route route) {
    const uint32_t combo = VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_PLUS;
    setup(route);
    poll(true, VPAD_BUTTON_A, VPAD_BUTTON_A);
    active(route);
    lastTouched = 1;
    touchDownMillis = now;
    poll(true, combo, VPAD_BUTTON_PLUS);
    assert(quick_blocked());
    neutral(route, true);
    poll(false, 0, 0);
    neutral(route, false);
    poll(true, 0, 0);
    neutral(route, false);
    poll(true, VPAD_BUTTON_DOWN, VPAD_BUTTON_DOWN);
    neutral(route, false);
    uint32_t shortcuts = VPAD_BUTTON_HOME | VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_MINUS;
    poll(true, VPAD_BUTTON_X | shortcuts, VPAD_BUTTON_X | shortcuts);
    assert(quick_legacy_preview());
    neutral(route, false);
    now += 3100;
    poll(true, VPAD_BUTTON_X | shortcuts, 0);
    assert(quick_legacy_preview() && state != STATE_STOP_STREAM);
    neutral(route, false);
    poll(false, 0, 0);
    assert(quick_legacy_preview());
    neutral(route, false);
    poll(true, VPAD_BUTTON_B, VPAD_BUTTON_B);
    assert(!quick_legacy_preview() && quick_blocked());
    neutral(route, false);
    poll(true, 0, 0);
    assert(quick_blocked() && quick_hud_visible());
    neutral(route, false);
    poll(true, VPAD_BUTTON_B, VPAD_BUTTON_B);
    neutral(route, false);
    poll(false, 0, 0);
    neutral(route, false);
    poll(true, VPAD_BUTTON_A, 0);
    neutral(route, false);
    poll(true, 0, 0);
    neutral(route, false);
    assert(!quick_blocked());
    poll(true, VPAD_BUTTON_Y, VPAD_BUTTON_Y);
    active(route);
}

int main(void) {
    setup(MOONLIGHT);
    assert(!quick_lab("tap") && quick_lab("padlab"));
    fresh=true; pad=(VPADStatus){0}; now=100;
    for (int i=0;i<12;i++) {
        assert(quick_lab("tap") && !quick_lab("tap"));
        now+=600; wiiu_input_update(); assert(captured_flags==X_FLAG);
        now+=80; wiiu_input_update(); assert(!captured_flags);
    }
    assert(!quick_lab("tap"));
    quick_reset(false,true); assert(!quick_lab("tap"));
    for (enum route route = MOONLIGHT; route <= STEAM_VIEW_ONLY; ++route) exercise(route);
    puts("Quick controls release and suppress Steam, DSU, external pads and pointer routes");
}
'''

VPAD_TYPES = r'''
#pragma once
#include <stdint.h>
typedef struct { float x, y; } Stick;
typedef struct { uint16_t x, y; int touched, validity; } VPADTouchData;
typedef struct { uint32_t hold, trigger; Stick leftStick, rightStick; VPADTouchData tpNormal; } VPADStatus;
typedef struct { uint32_t hold; Stick leftStick, rightStick; } Controller;
typedef struct { int extensionType; Controller pro, classic; } KPADStatus;
typedef int VPADReadError, KPADChan, KPADError;
#define VPAD_READ_SUCCESS 0
#define VPAD_VALID 0
#define VPAD_CHAN_0 0
#define KPAD_ERROR_OK 0
#define WPAD_EXT_PRO_CONTROLLER 1
#define WPAD_EXT_CLASSIC 2
#define WPAD_EXT_MPLUS_CLASSIC 3
#define VPADGetTPCalibratedPointEx(chan, scale, out, in) (*(out) = *(in))
'''


def run():
    source = (CLIENT / "input.c").read_text()
    extracted = []
    for first, last in REGIONS:
        start = source.index(first)
        end = source.index(last, start)
        line = source.count("\n", 0, start) + 1
        extracted.append(f'#line {line} "src/wiiu/input.c"\n{source[start:end]}')
    button_sources = "\n".join(extracted + [HOST, (CLIENT / "quick.c").read_text(),
                                              (CLIENT / "steam_pad.h").read_text()])
    buttons = []
    for prefix in ("VPAD_BUTTON_", "WPAD_PRO_", "WPAD_CLASSIC_"):
        names = sorted(set(re.findall(rf"\b{prefix}[A-Z0-9_]+", button_sources)))
        buttons.extend(f"#define {name} (1u << {bit})" for bit, name in enumerate(names))
    with tempfile.TemporaryDirectory(prefix="moonlight-quick-") as directory:
        temp = Path(directory)
        (temp / "vpad").mkdir()
        (temp / "vpad/input.h").write_text(VPAD_TYPES + "\n".join(buttons) + "\n")
        (temp / "client.inc").write_text("\n".join(extracted))
        (temp / "test.c").write_text(HOST)
        cmd = shlex.split(os.environ.get("CC", "cc"))
        cmd += ["-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-no-pie",
                "-fsanitize=address,undefined", "-I", str(temp), "-I", str(CLIENT),
                "-I", str(ROOT / "src"), "-I", str(ROOT / "third_party/moonlight-common-c/src"),
                "-I", str(ROOT / "third_party/steamlink"), str(temp / "test.c"),
                str(CLIENT / "quick.c"), "-o", str(temp / "test")]
        subprocess.run(cmd, check=True)
        env = os.environ.copy()
        env.setdefault("ASAN_OPTIONS", "detect_leaks=0")
        subprocess.run([str(temp / "test")], check=True, env=env)


if __name__ == "__main__":
    run()
