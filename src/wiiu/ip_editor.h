// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ip_wheel.h"
#include "ip_hints.h"

typedef enum { IP_IDLE, IP_REDRAW, IP_CONNECT, IP_CANCEL, IP_KEYBOARD } IpResult;
typedef enum { IP_ROLL, IP_DIGITS, IP_CONFIRM } IpMode;
typedef struct {
    IpWheelInput wheel;
    bool fresh, accept, back, keyboard, next_hint, digits;
    bool tap, touch_fresh, touched, valid;
    int x, y;
} IpInput;

typedef struct {
    IpWheel wheel;
    IpNetwork net;
    IpMode mode;
    IpHint hints[4];
    size_t count;
    int selected;
    unsigned edited;
    bool dragging, prefilled;
    uint32_t touch_ms;
    uint8_t pad[4];
    unsigned filled;
    int pad_index, key, digits, number;
    bool invalid;
    const char *const *saved;
    size_t saved_count;
} IpEditor;

// Saved strings and the pointer array must outlive the editor. Network and
// current are copied. Feed one snapshot per poll, draw only when dirty.
void ip_editor_open(IpEditor *e, const char *current, const IpNetwork *net,
                    const char *const *saved, size_t count);
IpResult ip_editor_update(IpEditor *e, const IpInput *sample);
void ip_editor_draw(const IpEditor *e);
// Optional label lookup for embedding in multilingual menus. Only internal
// labels are passed to this function, never addresses or format strings.
typedef const char *(*IpTranslate)(const char *english);
void ip_editor_draw_localized(const IpEditor *e, IpTranslate lookup);
