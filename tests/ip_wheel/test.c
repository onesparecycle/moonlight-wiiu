// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_wheel.h"

#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint8_t address[4] = {192, 168, 1, 0};

static bool sample(IpWheel *w, uint32_t now, unsigned pressed, unsigned held, float x, float y)
{
    IpWheel before = *w;
    IpWheelInput in = {now, pressed, held, x, y};
    bool dirty = ip_wheel_poll(w, &in);
    assert(w->cursor >= 0 && w->cursor < 4);
    assert(w->offset >= -.5f && w->offset < .5f);
    assert(dirty == (before.cursor != w->cursor || before.offset != w->offset ||
                     memcmp(before.octet, w->octet, sizeof(w->octet)) != 0));
    return dirty;
}

static void buttons(void)
{
    IpWheel w;
    ip_wheel_reset(&w, address, -1);
    assert(w.cursor == 3 && !w.offset);
    const unsigned keys[] = { IP_WHEEL_DOWN, IP_WHEEL_UP, IP_WHEEL_L, IP_WHEEL_R,
                              IP_WHEEL_ZL, IP_WHEEL_ZR, IP_WHEEL_RIGHT, IP_WHEEL_LEFT };
    const int expected[] = {255, 0, 246, 0, 255, 0, 0, 0};
    uint32_t now = 0;
    for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
        assert(sample(&w, now += 10, keys[i], keys[i], 0, 0));
        // D-pad and bumpers never repeat. Both triggers allow a short tap.
        int frames = keys[i] == IP_WHEEL_ZL || keys[i] == IP_WHEEL_ZR ? 25 : 250;
        for (int j = 0; j < frames; ++j)
            assert(!sample(&w, now += 10, 0, keys[i], 0, 0));
        assert(!sample(&w, now += 10, 0, 0, 0, 0));
        assert(w.octet[3] == expected[i]);
        assert(w.cursor == (keys[i] == IP_WHEEL_RIGHT ? 0 : 3));
        assert(!memcmp(w.octet, address, 3));
    }

    assert(ip_wheel_step(&w, 0, 0) && w.cursor == 0);
    assert(!ip_wheel_step(&w, 0, 256));
    assert(!ip_wheel_step(&w, -1, 1) && !ip_wheel_step(&w, 4, 1));
    assert(ip_wheel_step(&w, 0, INT_MAX) && w.octet[0] == 191);
    ip_wheel_reset(&w, w.octet, 2);
    assert(w.octet[0] == 191 && w.cursor == 2);
    ip_wheel_reset(&w, address, 4);
    assert(w.cursor == 3 && !sample(&w, 0, 1u << 12, 0, 0, 0));
}

// Zero fps plays a deliberately irregular sequence including dropped polls.
static IpWheel trace(unsigned fps, unsigned held, float x, float y, uint32_t length)
{
    static const unsigned gaps[] = {17, 7, 53, 144, 10, 29, 0, 150, 88, 52};
    IpWheel w;
    ip_wheel_reset(&w, address, 3);
    const uint32_t start = UINT32_MAX - 900u; // cross the timer wrap
    sample(&w, start - 1, 0, 0, 0, 0);
    sample(&w, start, held, held, x, y);
    uint32_t t = 0;
    for (unsigned i = 0; t < length; ++i) {
        if (fps) t = (i + 1) * 1000 / fps;
        else t += gaps[i % (sizeof(gaps) / sizeof(*gaps))];
        if (t > length) t = length;
        sample(&w, start + t, 0, held, x, y);
    }
    assert(!memcmp(w.octet, address, 3));
    return w;
}

static void timing(void)
{
    const unsigned rates[] = {30, 60, 120, 0};
    IpWheel partial = trace(60, IP_WHEEL_ZR, 0, 0, 973);
    assert(partial.offset != 0);
    for (unsigned i = 0; i < sizeof(rates) / sizeof(*rates); ++i) {
        unsigned fps = rates[i];
        assert(trace(fps, 0, .03f, .28f, 1000).octet[3] == 4);
        assert(trace(fps, 0, .04f, .64f, 2000).octet[3] == 57);
        assert(trace(fps, 0, .08f, 1, 1000).octet[3] == 200);
        assert(trace(fps, 0, 0, -1.05f, 1000).octet[3] == 56);
        assert(trace(fps, 0, 0, 1, 1280).octet[3] == 0);
        IpWheel during = trace(fps, IP_WHEEL_ZR, 0, 0, 973);
        assert(during.octet[3] == partial.octet[3] && during.offset == partial.offset);
        // One tap + 204 rows in the ramp + 150 at the top speed.
        assert(trace(fps, IP_WHEEL_ZR, 0, 0, 3000).octet[3] == 99);
        assert(trace(fps, IP_WHEEL_ZL, 0, 0, 3000).octet[3] == 157);
        assert(trace(fps, 0, 1, .2f, 419).cursor == 0);
        assert(trace(fps, 0, 1, .2f, 420).cursor == 1);
        assert(trace(fps, 0, -1, 0, 600).cursor == 0);
    }
}

static void stick(void)
{
    IpWheel w;
    ip_wheel_reset(&w, address, 3);
    // Stick was already deflected on entry and cannot inherit an old gesture.
    assert(!sample(&w, 0, 0, 0, 1, 0));
    assert(!sample(&w, 100, 0, 0, 0, 1));
    assert(!sample(&w, 120, 0, 0, 0, 0));
    uint32_t t = 120;
    for (int i = 0; i < 500; ++i) {
        float noise = (float)(i % 55 - 27) / 100;
        assert(!sample(&w, t += 16, 0, 0, .19f, noise));
    }
    assert(!sample(&w, t += 16, 0, 0, .73f, .72f));
    assert(!sample(&w, t += 16, 0, 0, 0, .3f));
    assert(sample(&w, t += 100, 0, 0, .03f, .23f));
    assert(w.offset == .4f && !w.octet[3]);
    assert(sample(&w, t += 16, 0, 0, 0, .19f));
    assert(!w.offset && !w.octet[3]);

    // Reversing or rotating without centering must not edit a new octet.
    assert(sample(&w, t += 16, 0, 0, .65f, .04f) && w.cursor == 0);
    assert(!sample(&w, t += 16, 0, 0, .5f, .04f));
    assert(!sample(&w, t += 16, 0, 0, .3f, .04f));
    assert(!sample(&w, t += 16, 0, 0, -1, 0));
    assert(!sample(&w, t += 16, 0, 0, 0, 1));
    assert(!sample(&w, t += 16, 0, 0, 0, 0));
    assert(!sample(&w, t += 16, 0, 0, 0, -1));
    assert(sample(&w, t += 12, 0, 0, 0, -1) && w.octet[0] == 190);
    assert(sample(&w, t += 12, 0, 0, .85f, -.3f) && !w.offset);
    assert(w.cursor == 0 && w.octet[0] == 190);

    // Test direct reversal, a diagonal change, and leaving only the locked
    // axis's deadzone. Once blocked, holding the new direction stays inert.
    const float next[][4] = {
        {1, 0, -1, 0}, {-1, 0, -.5f, .8f}, {0, 1, 0, -1}, {0, -1, .3f, -.1f}
    };
    for (unsigned i = 0; i < sizeof(next) / sizeof(*next); ++i) {
        const float *v = next[i];
        sample(&w, t += 10, 0, 0, 0, 0);
        sample(&w, t += 10, 0, 0, v[0], v[1]);
        assert(!sample(&w, t += 10, 0, 0, v[2], v[3]));
        assert(!sample(&w, t += 10, 0, 0, -v[0], -v[1]));
    }
}

static void interruptions(void)
{
    IpWheel w;
    ip_wheel_reset(&w, address, 3);
    sample(&w, 10, 0, 0, 0, 0);
    sample(&w, 20, 0, 0, 0, 1);
    assert(sample(&w, 33, 0, 0, 0, 1) && w.octet[3] == 3);
    assert(sample(&w, 190, 0, 0, 0, 1) && !w.offset);
    assert(!sample(&w, 240, 0, 0, 0, 1));
    assert(!sample(&w, 245, 0, 0, 0, 0));
    assert(!sample(&w, 255, 0, 0, NAN, 1));
    assert(!sample(&w, 265, 0, 0, 0, INFINITY));
    assert(w.octet[3] == 3 && w.cursor == 3);

    unsigned both = IP_WHEEL_ZL | IP_WHEEL_ZR;
    assert(sample(&w, 300, IP_WHEEL_ZR, IP_WHEEL_ZR, 0, 0));
    assert(!sample(&w, 400, 0, IP_WHEEL_ZR, 0, 0));
    assert(!sample(&w, 500, IP_WHEEL_ZL, both, 0, 0));
    for (uint32_t t = 550; t < 1200; t += 50)
        assert(!sample(&w, t, 0, IP_WHEEL_ZR, 0, 0));
    assert(!sample(&w, 1200, IP_WHEEL_UP | IP_WHEEL_DOWN, 0, 0, 0));
    assert(w.octet[3] == 4);

    assert(sample(&w, 1300, IP_WHEEL_ZL, IP_WHEEL_ZL, 0, 0));
    assert(!sample(&w, 1650, 0, IP_WHEEL_ZL, 0, 0));
    assert(!sample(&w, 1750, 0, IP_WHEEL_ZL, 0, 0));
    assert(w.octet[3] == 3);

    // Modal close disables scrolling. No release samples arrive while hidden.
    sample(&w, 1800, 0, 0, 0, 0);
    sample(&w, 1810, 0, 0, 0, .28f);
    assert(sample(&w, 1910, 0, 0, 0, .28f));
    assert(ip_wheel_cancel(&w) && !ip_wheel_cancel(&w));
    assert(!sample(&w, 1920, 0, 0, 0, .8f));
    assert(!sample(&w, 2000, 0, 0, 0, .8f));
    assert(!sample(&w, 2020, 0, 0, 0, 0));
    assert(!w.offset && w.octet[3] == 3);
}

static void drag(void)
{
    IpWheel w;
    ip_wheel_reset(&w, address, 3);
    assert(!ip_wheel_drag(&w, 50, 12));
    assert(!ip_wheel_drag_begin(&w, -1, 100));
    assert(!ip_wheel_drag_begin(&w, 4, 100));
    assert(ip_wheel_drag_begin(&w, 2, 420));
    assert(!ip_wheel_drag(&w, 420, 12));
    assert(!ip_wheel_drag(&w, 250, 0));
    assert(ip_wheel_drag(&w, 424, 12) && w.octet[2] == 1 && w.offset > 0);
    assert(ip_wheel_drag(&w, 432, 12) && w.octet[2] == 2 && !w.offset);
    assert(ip_wheel_drag(&w, 360, 24) && w.octet[2] == 255);
    assert(ip_wheel_drag(&w, 302, 11));
    for (int y = 303; y <= 360; ++y) assert(ip_wheel_drag(&w, y, 11));
    assert(w.octet[2] == 255 && !w.offset);
    assert(ip_wheel_drag(&w, 358, 24) && ip_wheel_cancel(&w));
    assert(!ip_wheel_drag(&w, 240, 4) && !w.offset);
    assert(w.cursor == 2 && w.octet[2] == 255 && !w.octet[3]);
    assert(!ip_wheel_drag_begin(&w, 2, INT_MIN));
    assert(ip_wheel_drag(&w, INT_MAX, 1));
    assert(ip_wheel_drag(&w, INT_MIN, 1) && w.octet[2] == 255);
    assert(!ip_wheel_drag_begin(&w, 2, 300));
    assert(!ip_wheel_drag(&w, 44, 1));
    assert(ip_wheel_drag(&w, 50, 12) && w.octet[2] == 0 && w.offset == -.5f);
    assert(sample(&w, 0, 0, 0, 0, 0));
    assert(!ip_wheel_drag(&w, 200, 1));
}

int main(void)
{
    buttons();
    timing();
    stick();
    interruptions();
    drag();
    puts("IP wheel controls passed (30/60/120 Hz and irregular samples)");
}
