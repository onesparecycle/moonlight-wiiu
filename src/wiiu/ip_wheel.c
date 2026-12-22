// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_wheel.h"

#include <math.h>
#include <stdlib.h>

// Signed motion selects direction (+ up/right). Integer millionths of a
// row let frames carry fractional travel without changing repeat timing.
enum { ROLL = 1, SELECT, TRIGGER, DRAG };
enum { ROW = 1000000 };

void ip_wheel_reset(IpWheel *w, const uint8_t octet[4], int cursor)
{
    IpWheel initial = {.cursor = cursor >= 0 && cursor < 4 ? cursor : 3, .wait_neutral = true};
    for (int i = 0; i < 4; ++i) initial.octet[i] = octet[i];
    *w = initial;
}

bool ip_wheel_cancel(IpWheel *w)
{
    bool changed = w->remainder != 0;
    w->motion = w->remainder = 0;
    w->offset = 0;
    w->age_ms = 0;
    w->wait_neutral = true;
    return changed;
}

bool ip_wheel_step(IpWheel *w, int cursor, int delta)
{
    if (cursor < 0 || cursor >= 4) return false;
    bool changed = ip_wheel_cancel(w);
    int before = w->octet[cursor];
    w->octet[cursor] = (uint8_t)(before + delta % 256);
    changed |= cursor != w->cursor || before != w->octet[cursor];
    w->cursor = cursor;
    return changed;
}

// Keep the nearest whole value ready to apply, even mid-gesture. Exactly
// halfway between two rows always selects the higher one, in either direction.
static bool travel(IpWheel *w, int64_t delta)
{
    if (delta == 0) return false;
    int64_t total = w->remainder + delta;
    int64_t steps = total / ROW;
    int part = (int)(total % ROW);
    if (part >= ROW / 2) { ++steps; part -= ROW; }
    if (part < -ROW / 2) { --steps; part += ROW; }
    w->octet[w->cursor] = (uint8_t)(w->octet[w->cursor] + steps);
    bool changed = part != w->remainder || steps % 256 != 0;
    w->remainder = part;
    w->offset = (float)part / ROW;
    return changed;
}

bool ip_wheel_drag_begin(IpWheel *w, int cursor, int y)
{
    if (cursor < 0 || cursor >= 4) return false;
    bool changed = ip_wheel_step(w, cursor, 0);
    w->motion = DRAG;
    w->drag_y = y;
    return changed;
}

bool ip_wheel_drag(IpWheel *w, int y, int pixels_per_step)
{
    if (w->motion != DRAG || pixels_per_step <= 0) return false;
    // Differencing absolute positions preserves a round trip, even when
    // pixels_per_step does not divide ROW. Precision can change mid-drag.
    int64_t from = (int64_t)w->drag_y * ROW / pixels_per_step;
    int64_t to = (int64_t)y * ROW / pixels_per_step;
    w->drag_y = y;
    return travel(w, from - to);
}

static bool wheel_press(IpWheel *w, unsigned button)
{
    int cursor = w->cursor;
    switch (button) {
    case IP_WHEEL_LEFT:  return ip_wheel_step(w, (cursor + 3) % 4, 0);
    case IP_WHEEL_RIGHT: return ip_wheel_step(w, (cursor + 1) % 4, 0);
    case IP_WHEEL_UP:    return ip_wheel_step(w, cursor, 1);
    case IP_WHEEL_DOWN:  return ip_wheel_step(w, cursor, -1);
    case IP_WHEEL_L:     return ip_wheel_step(w, cursor, -10);
    case IP_WHEEL_R:     return ip_wheel_step(w, cursor, 10);
    case IP_WHEEL_ZL:
    case IP_WHEEL_ZR: {
        int sign = button == IP_WHEEL_ZR ? 1 : -1;
        ip_wheel_step(w, cursor, sign);
        w->motion = sign * TRIGGER;
        return true;
    }
    default: return ip_wheel_cancel(w);
    }
}

// Integrate a linear speed ramp from 4 to 200 rows/s over two seconds,
// after a 250 ms tap window. Clamp the clock once speed is constant.
static int ramp(uint32_t age_ms)
{
    int t = age_ms > 250 ? (int)age_ms - 250 : 0;
    return t * (4000 + 49 * t);
}

static bool repeat(IpWheel *w, uint32_t dt)
{
    uint32_t end = w->age_ms + dt;
    uint32_t capped = end > 2250 ? 2250 : end;
    int delta = ramp(capped) - ramp(w->age_ms) + (int)(end - capped) * 200000;
    w->age_ms = capped;
    return travel(w, w->motion > 0 ? delta : -delta);
}

static bool stick(IpWheel *w, float x, float y, uint32_t dt)
{
    float ax = fabsf(x), ay = fabsf(y);
    if (ax <= IP_WHEEL_NEUTRAL && ay <= IP_WHEEL_NEUTRAL) {
        bool changed = ip_wheel_cancel(w);
        w->wait_neutral = false;
        return changed;
    }
    if (w->wait_neutral) return false;

    // Lock an axis until center so a diagonal cannot edit a second octet.
    if (!w->motion) {
        if (ay >= .28f && ay > ax * 1.2f) {
            w->motion = y > 0 ? ROLL : -ROLL;
            return false;
        }
        if (ax < .62f || ax <= ay * 1.4f) return false;
        w->motion = x > 0 ? SELECT : -SELECT;
    } else if (abs(w->motion) == SELECT) {
        if (x * (float)w->motion <= 0 || ax < .42f || ax <= ay)
            return ip_wheel_cancel(w);
        w->age_ms += dt;
        if (w->age_ms < 420) return false;
        w->age_ms -= 180;
    } else {
        if (y * (float)w->motion <= 0 || ay <= IP_WHEEL_NEUTRAL || ay <= ax)
            return ip_wheel_cancel(w);
        float u = (fminf(1, fmaxf(.28f, ay)) - .28f) / .72f;
        int rate = 4000 + (int)(196000 * u * u * u + .5f);
        return travel(w, w->motion * rate * (int)dt);
    }
    w->cursor = (w->cursor + (w->motion > 0 ? 1 : 3)) % 4;
    return true;
}

bool ip_wheel_poll(IpWheel *w, const IpWheelInput *input)
{
    uint32_t dt = input->now_ms - w->last_ms;
    w->last_ms = input->now_ms;
    bool changed = false;
    if (dt > IP_WHEEL_MAX_GAP_MS || w->motion == DRAG) changed = ip_wheel_cancel(w);

    // Require a fresh edge after a chord, a lost sample stream, or a return
    // from another screen. A held key alone can only continue its own trigger.
    unsigned buttons = input->held | input->pressed;
    if (buttons && (buttons & (buttons - 1u)))
        changed |= ip_wheel_cancel(w);
    else if (input->pressed)
        changed |= wheel_press(w, input->pressed);
    else if ((buttons == IP_WHEEL_ZL && w->motion == -TRIGGER) ||
             (buttons == IP_WHEEL_ZR && w->motion == TRIGGER))
        changed |= repeat(w, dt);
    else if (buttons || !isfinite(input->stick_x) || !isfinite(input->stick_y))
        changed |= ip_wheel_cancel(w);
    else {
        if (abs(w->motion) == TRIGGER) changed |= ip_wheel_cancel(w);
        changed |= stick(w, input->stick_x, input->stick_y, dt);
    }
    return changed;
}
