// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_editor.h"
#include "ip_layout.h"
#include <string.h>

static void suggest(IpEditor *e)
{
    e->selected = -1;
    e->count = ip_hints(&e->net,e->saved,e->saved_count,e->wheel.octet,e->edited,e->hints,4);
}

void ip_editor_open(IpEditor *e, const char *current, const IpNetwork *net,
                    const char *const *saved, size_t count)
{
    uint8_t ip[] = {192,168,1,100};
    *e = (IpEditor){.saved=saved, .saved_count=count};
    if (net) e->net = *net;
    if (!ip_parse(current,ip)) ip_prefill(net,ip);
    ip_wheel_reset(&e->wheel,ip,3);
    suggest(e);
}

static void stop(IpEditor *e)
{
    e->dragging = false;
    ip_wheel_cancel(&e->wheel);
}

static IpResult choose(IpEditor *e, int index)
{
    stop(e);
    e->selected = index;
    IpHint *h = &e->hints[index];
    ip_wheel_reset(&e->wheel,h->ip,h->octets < 4 ? h->octets : 3);
    // Keep the list stable until a manual edit so Y can cycle every option.
    return IP_REDRAW;
}

static IpResult apply(IpEditor *e)
{
    stop(e);
    switch (ip_classify(&e->net,e->wheel.octet)) {
        case IP_PRIVATE: case IP_LINK_LOCAL: return IP_CONNECT;
        case IP_PUBLIC: case IP_CGNAT:
            if (e->mode == IP_CONFIRM) return IP_CONNECT;
            e->mode = IP_CONFIRM;
            break;
        default: break;
    }
    return IP_REDRAW;
}

static IpResult keypad(IpEditor *e, const IpInput *s, bool right)
{
    unsigned b = s->wheel.pressed;
    int key = e->key;
    if (s->tap) {
        key = -1;
        for (int i=0; i<12; ++i)
            if (ui_hit(ip_digit_rect(i),s->x,s->y)) key=i;
        if (right) key=11;
        if (key < 0) return IP_IDLE;
        e->key = key;
    } else if (!s->accept) {
        if (b & IP_WHEEL_UP) e->key = (key+9)%12;
        else if (b & IP_WHEEL_DOWN) e->key = (key+3)%12;
        else if (b & IP_WHEEL_LEFT) e->key = key/3*3+(key+2)%3;
        else if (b & IP_WHEEL_RIGHT) e->key = key/3*3+(key+1)%3;
        else if (s->digits) key = 11;
        else if (s->next_hint) key = 9;
        else return IP_IDLE;
        if (!s->digits && !s->next_hint) return IP_REDRAW;
    }
    if (key == 11) {
        if (!e->digits || e->invalid) { e->invalid=true; return IP_REDRAW; }
        int i=e->wheel.cursor;
        ip_wheel_step(&e->wheel,i,e->number-e->wheel.octet[i]);
        e->edited |= 1u<<i;
        suggest(e);
        e->mode = IP_ROLL;
    } else if (key == 9) {
        e->invalid=false;
        if (e->digits) { --e->digits; e->number/=10; }
    } else {
        int n = 10*e->number+(key == 10 ? 0 : key+1);
        e->invalid = e->digits==3 || n>255;
        if (!e->invalid) {
            if (!e->digits || e->number) ++e->digits;
            e->number=n;
        }
    }
    return IP_REDRAW;
}

IpResult ip_editor_update(IpEditor *e, const IpInput *s)
{
    int action = -1;
    if (s->tap) {
        for (int i=0; i<=IP_APPLY; ++i)
            if (ui_hit(ip_action_rect(i),s->x,s->y)) action = i;
    }
    if (s->back || action==IP_BACK) {
        stop(e);
        if (e->mode==IP_ROLL) return IP_CANCEL;
        e->mode = IP_ROLL;
        return IP_REDRAW;
    }
    if (e->mode == IP_CONFIRM)
        return s->accept || action==IP_APPLY ? apply(e) : IP_IDLE;
    if (e->mode == IP_DIGITS) return keypad(e,s,action==IP_APPLY);
    if (s->keyboard || action==IP_NAME) { stop(e); return IP_KEYBOARD; }
    if (s->digits || action==IP_PAD) {
        stop(e);
        e->key=e->digits=e->number=0;
        e->invalid=false;
        e->mode=IP_DIGITS;
        return IP_REDRAW;
    }
    if (e->count && (s->next_hint || action==IP_HINT))
        return choose(e,(e->selected+1)%(int)e->count);
    if (s->accept || action==IP_APPLY) return apply(e);

    IpWheel *w=&e->wheel;
    uint8_t old[4];
    memcpy(old,w->octet,4);
    bool changed=false;
    if (s->tap) {
        changed = w->offset != 0;
        stop(e);
        for (int i=0; i<(int)e->count; ++i)
            if (ui_hit(ip_choice(i),s->x,s->y)) return choose(e,i);
        for (int i=0; i<4; ++i) {
            UiRect r=ip_column(i);
            if (!ui_hit(r,s->x,s->y)) continue;
            int y=s->y-r.y;
            if (y<76 || y>=r.h-76) ip_wheel_step(w,i,y<76 ? 1 : -1);
            else { ip_wheel_drag_begin(w,i,s->y); e->dragging=true; }
            changed=true;
            break;
        }
    } else if (e->dragging) {
        if (s->touch_fresh && !s->touched) { e->dragging=false; changed=ip_wheel_cancel(w); }
        else if (s->touch_fresh && s->valid) changed=ip_wheel_drag(w,s->y,12);
    } else if (s->fresh) changed=ip_wheel_poll(w,&s->wheel);
    if (memcmp(old,w->octet,4)) {
        e->edited |= 1u<<w->cursor;
        suggest(e);
    }
    return changed ? IP_REDRAW : IP_IDLE;
}
