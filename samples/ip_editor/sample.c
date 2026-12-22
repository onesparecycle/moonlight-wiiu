// SPDX-License-Identifier: GPL-3.0-or-later
// A scripted application using only the public controls and editor interfaces.
#include "ip_editor.h"
#include "system_ui.h"

#include <assert.h>
#include <string.h>

void capture(const char *file);

static void check(IpEditor *editor, IpInput input, IpResult expected)
{
    IpResult result = ip_editor_update(editor, &input);
    assert(result == expected);
}

static void settings(const IpNetwork *net, const char *host)
{
    char local[16], mask[16];
    ip_format(net->local, local);
    ip_format(net->mask, mask);

    ui_screen("Connection Settings");
    ui_center(ui_rect(80, 119, 1120, 62), 30, UI_INK,
              "Choose the computer to connect to on your network.");

    ui_face(ui_rect(148, 212, 984, 176), 24, UI_INSET);
    Font_Label(202, 271, 29, 400, UI_MUTED, "Wii U Address");
    Font_Label(202, 350, 29, 400, UI_MUTED, "Subnet Mask");
    ui_fill(ui_rect(189, 299, 902, 2), 0, UI_EDGE);
    ui_center(ui_rect(605, 218, 470, 80), 32, UI_INK, local);
    ui_center(ui_rect(605, 302, 470, 80), 32, UI_INK, mask);

    UiRect edit = ui_rect(148, 421, 984, 119);
    ui_face(edit, 28, UI_SELECTED);
    Font_Label(202, 493, 32, 400, UI_ACCENT, "Host Address");
    ui_center(ui_rect(605, 421, 470, 119), 38, UI_ACCENT, host);
    ui_chevron(1076, 480, 1, 0, UI_ACCENT);
    ui_action(ui_rect(64, 635, 225, 64), UI_NORMAL, 25, "B", "Back");
    ui_action(ui_rect(914, 635, 302, 64), UI_SELECTED, 25, "A", "Edit Address");
    Font_EndCanvas();

    assert(ui_hit(edit, 640, 480) && !ui_hit(edit, edit.x + edit.w, 480));
}

int main(void)
{
    const IpNetwork net = {{192, 168, 50, 23}, {255, 255, 255, 0}};
    const char *saved[] = {"10.0.0.18", "192.168.50.42"};
    IpEditor editor;
    Font_Init();
    ip_editor_open(&editor, NULL, &net, saved, 2);
    assert(editor.mode == IP_ROLL && editor.wheel.cursor == 3);
    assert(ip_same_subnet(&net, editor.wheel.octet));
    ip_editor_draw(&editor);
    capture("wheel.ppm");

    // Accept a suggestion into the draft. Back from the keypad keeps the draft.
    check(&editor, (IpInput){.next_hint = true}, IP_REDRAW);
    check(&editor, (IpInput){.digits = true}, IP_REDRAW);
    assert(editor.mode == IP_DIGITS);
    ip_editor_draw(&editor);
    capture("keypad.ppm");
    check(&editor, (IpInput){.back = true}, IP_REDRAW);
    assert(editor.mode == IP_ROLL);

    // Only the calling application decides how to use a completed address.
    char host[16];
    check(&editor, (IpInput){.accept = true}, IP_CONNECT);
    ip_format(editor.wheel.octet, host);
    assert(!strcmp(host, saved[1]));
    settings(&net, host);
    capture("settings.ppm");

    // A canceled edit leaves the caller's address unchanged.
    ip_editor_open(&editor, host, &net, saved, 2);
    check(&editor, (IpInput){.fresh = true}, IP_IDLE);
    check(&editor, (IpInput){.fresh = true, .wheel = {.pressed = IP_WHEEL_UP}}, IP_REDRAW);
    assert(editor.wheel.octet[3] == 43);
    check(&editor, (IpInput){.back = true}, IP_CANCEL);
    ip_editor_open(&editor, host, &net, saved, 2);
    assert(editor.wheel.octet[3] == 42);
    check(&editor, (IpInput){.keyboard = true}, IP_KEYBOARD);
    Font_Deinit();
    return 0;
}
