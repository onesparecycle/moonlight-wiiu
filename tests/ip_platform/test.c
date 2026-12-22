// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_platform.h"
#include "ip_wheel.h"
#include "menu_touch.h"

#include <arpa/inet.h>
#include <assert.h>
#include <limits.h>
#include <nn/ac/ac_c.h>
#include <nsysnet/netconfig.h>
#include <padscore/kpad.h>
#include <stdio.h>
#include <string.h>

static uint64_t now;
static int vreads, kreads[4], vcount, kcount[4], verror, kerror[4];
static VPADStatus vpad;
static KPADStatus kpad[4];
static VPADTouchData calibrated;

int VPADRead(int channel, VPADStatus *output, uint32_t count, VPADReadError *error)
{
    assert(channel == VPAD_CHAN_0 && count == 1);
    ++vreads;
    *error = verror;
    *output = vpad; // Deliberately leave stale data even on failure.
    return vcount;
}

int KPADReadEx(KPADChan channel, KPADStatus *output, uint32_t count, KPADError *error)
{
    assert(channel >= 0 && channel < 4 && count == 1);
    ++kreads[channel];
    *error = kerror[channel];
    *output = kpad[channel];
    return kcount[channel];
}

void VPADGetTPCalibratedPointEx(int channel, int size, VPADTouchData *point, const VPADTouchData *raw)
{
    assert(channel == VPAD_CHAN_0 && size == VPAD_TP_1280X720);
    assert(raw->touched && raw->validity == VPAD_VALID);
    *point = calibrated;
}

#define millis() now
#include "poll.inc"

static IpPlatformInput poll_once(uint32_t expected)
{
    vreads = 0;
    memset(kreads, 0, sizeof kreads);
    now += 16;
    assert(wiiu_input_buttons_triggered() == expected);
    IpPlatformInput input = ip_platform_input();
    assert(input.ms == (uint32_t)now);
    assert(vreads == 1);
    for (int i = 0; i < 4; ++i) assert(kreads[i] == 1);
    return input;
}

static void test_gamepad(void)
{
    now = UINT32_MAX-16u;
    vcount = 1;
    vpad = (VPADStatus){
        .trigger = VPAD_BUTTON_A, .hold = VPAD_BUTTON_ZR | VPAD_BUTTON_DOWN,
        .leftStick = { -0.75f, 0.25f }, .tpNormal = { 2211, 2022, 1, VPAD_VALID }
    };
    calibrated = (VPADTouchData){ 1279, 719, 1, VPAD_VALID };
    IpPlatformInput a = poll_once(VPAD_BUTTON_A);
    assert(a.fresh && a.touch_fresh && a.hold == vpad.hold);
    assert(a.stick_x == -0.75f && a.stick_y == 0.25f);
    assert(a.touched && a.valid && a.x == 1279 && a.y == 719);
    int x, y;
    assert(menu_touch_take(&x, &y) && x == a.x && y == a.y);

    vcount = 0;
    IpPlatformInput b = poll_once(0);
    assert(b.ms - a.ms == 16 && !b.fresh && !b.touch_fresh && !b.touched && !b.valid);
    assert(!b.hold && !b.stick_x && !b.stick_y && !b.x && !b.y);
    vcount = 1;
    verror = VPAD_READ_BUSY;
    assert(!poll_once(0).fresh);

    verror = VPAD_READ_SUCCESS;
    vpad.trigger = 0;
    vpad.tpNormal.validity = VPAD_INVALID_Y;
    b = poll_once(0);
    assert(b.touch_fresh && b.touched && !b.valid);
    vpad.tpNormal.validity = VPAD_VALID;
    const VPADTouchData bad[] = {
        { 1280, 0, 1, VPAD_VALID }, { 0, 720, 1, VPAD_VALID },
        { 500, 300, 1, VPAD_INVALID_X }, { 500, 300, 0, VPAD_VALID }
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        calibrated = bad[i];
        b = poll_once(0);
        assert(b.touch_fresh && b.touched && !b.valid && !b.x && !b.y);
    }
    calibrated = (VPADTouchData){ 402, 151, 1, VPAD_VALID };
    b = poll_once(0);
    assert(b.touched && b.valid && b.x == 402 && b.y == 151);
    assert(!menu_touch_take(&x, &y)); // A held drag cannot start another tap.
    vpad.tpNormal.touched = 0;
    b = poll_once(0);
    assert(b.touch_fresh && !b.touched && !b.valid);
}

static void test_extensions(void)
{
    kpad[1] = (KPADStatus){
        .extensionType = WPAD_EXT_PRO_CONTROLLER,
        .pro = { WPAD_PRO_TRIGGER_ZL | WPAD_PRO_BUTTON_UP,
                 WPAD_PRO_BUTTON_B | WPAD_PRO_BUTTON_STICK_R, { 0.0f, 1.0f } }
    };
    kcount[1] = 1;
    IpPlatformInput a = poll_once(VPAD_BUTTON_B | VPAD_BUTTON_STICK_R);
    assert(a.touch_fresh && a.fresh && a.stick_x == 0 && a.stick_y == 1);
    assert(a.hold == (vpad.hold | VPAD_BUTTON_ZL | VPAD_BUTTON_UP));
    vcount = 0;
    a = poll_once(VPAD_BUTTON_B | VPAD_BUTTON_STICK_R);
    assert(!a.touch_fresh && a.fresh && a.hold == (VPAD_BUTTON_ZL | VPAD_BUTTON_UP));

    kcount[1] = 0;
    assert(!poll_once(0).fresh);
    kcount[1] = 1;
    kerror[1] = KPAD_ERROR_BUSY;
    assert(!poll_once(0).fresh);
    kerror[1] = KPAD_ERROR_OK;
    kpad[1].error = KPAD_ERROR_NO_SAMPLES;
    assert(!poll_once(0).fresh);
    kpad[1].error = KPAD_ERROR_OK;
    kpad[1].extensionType = 0;
    assert(!poll_once(0).fresh);

    kcount[3] = 1;
    kpad[3] = (KPADStatus){
        .extensionType = WPAD_EXT_CLASSIC,
        .classic = { WPAD_CLASSIC_BUTTON_ZR | WPAD_CLASSIC_BUTTON_L,
                     WPAD_CLASSIC_BUTTON_LEFT | WPAD_CLASSIC_BUTTON_PLUS, { 0.75f, -0.5f } }
    };
    for (int i = 0; i < 2; ++i) {
        a = poll_once(VPAD_BUTTON_LEFT | VPAD_BUTTON_PLUS);
        assert(a.fresh && !a.touch_fresh && a.hold == (VPAD_BUTTON_ZR | VPAD_BUTTON_L));
        assert(a.stick_x == 0.75f && a.stick_y == -0.5f);
        kpad[3].extensionType = WPAD_EXT_MPLUS_CLASSIC;
    }
}

static void wheel_frame(IpWheel *wheel, uint32_t buttons)
{
    IpPlatformInput s = poll_once(buttons);
    if (!s.fresh) return;
    // This trace uses only the physical ZR button and the analog axes.
    assert(!((buttons | s.hold) & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT |
              VPAD_BUTTON_UP | VPAD_BUTTON_DOWN | VPAD_BUTTON_STICK_R)));
    ip_wheel_poll(wheel, &(IpWheelInput){
        s.ms, buttons & VPAD_BUTTON_ZR ? IP_WHEEL_ZR : 0,
        s.hold & VPAD_BUTTON_ZR ? IP_WHEEL_ZR : 0, s.stick_x, s.stick_y
    });
}

static void test_mixed_motion(void)
{
    now += 1000;
    vcount = 1;
    vpad = (VPADStatus){0};
    memset(kcount, 0, sizeof kcount);
    IpWheel wheel;
    ip_wheel_reset(&wheel, (uint8_t[]){10,0,0,0}, 3);
    wheel_frame(&wheel, 0);

    kcount[1] = 1;
    kpad[1] = (KPADStatus){ .extensionType = WPAD_EXT_PRO_CONTROLLER,
        .pro = { .hold = WPAD_PRO_TRIGGER_ZR, .trigger = WPAD_PRO_TRIGGER_ZR } };
    wheel_frame(&wheel, VPAD_BUTTON_ZR);
    kpad[1].pro.trigger = 0;
    for (int i = 0; i < 25; ++i) {
        kcount[1] = 0;
        wheel_frame(&wheel, 0);
        IpPlatformInput skipped = ip_platform_input();
        assert(!skipped.fresh && skipped.touch_fresh && !skipped.hold);
        kcount[1] = 1;
        wheel_frame(&wheel, 0);
    }
    assert(wheel.octet[3] == 18); // Tap plus 800 ms held across alternating reports.
    kcount[1] = 0;
    for (int i = 0; i < 6; ++i) wheel_frame(&wheel, 0);
    kcount[1] = 1;
    kpad[1].pro.hold = 0;
    wheel_frame(&wheel, 0);
    assert(wheel.octet[3] == 18 && wheel.offset == 0); // No travel on release.

    kpad[1].pro.leftStick.y = 1;
    kpad[1].pro.hold = kpad[1].pro.trigger = WPAD_PRO_STICK_L_EMULATION_UP;
    wheel_frame(&wheel, 0);
    kpad[1].pro.trigger = 0;
    kcount[1] = 0;
    wheel_frame(&wheel, 0);
    kcount[1] = 1;
    wheel_frame(&wheel, 0);
    assert(wheel.octet[3] == 24); // 32 ms of full-speed stick motion.
    kcount[1] = 0;
    for (int i = 0; i < 15; ++i) wheel_frame(&wheel, 0);
    assert(ip_platform_input().fresh && !wheel.offset && wheel.octet[3] == 24);

    // GamePad and Classic emulation flags must not become extra steps or
    // alias Pro stick-clicks, even when both controllers are connected.
    kcount[3] = 1;
    kpad[3] = (KPADStatus){ .extensionType = WPAD_EXT_CLASSIC };
    vpad.hold = vpad.trigger = VPAD_STICK_L_EMULATION_UP;
    vpad.leftStick.y = 1;
    wheel_frame(&wheel, VPAD_STICK_L_EMULATION_UP);
    vpad.trigger = 0;
    vcount = 0;
    wheel_frame(&wheel, 0);
    assert(!ip_platform_input().fresh && !ip_platform_input().touch_fresh);
    vcount = 1;
    wheel_frame(&wheel, 0);
    assert(wheel.octet[3] == 30);
    vpad = (VPADStatus){0};
    wheel_frame(&wheel, 0);
    kpad[3].classic.leftStick.x = -1;
    kpad[3].classic.hold = kpad[3].classic.trigger = WPAD_CLASSIC_STICK_L_EMULATION_LEFT;
    wheel_frame(&wheel, 0);
    assert(wheel.cursor == 2 && !ip_platform_input().hold);
}

static int ac_status, init_status, address_status[2], mask_status[2];
static int opens, closes, mask_reads[2];
static uint32_t active, addresses[2], masks[2];

NNResult ACGetAssignedAddress(uint32_t *address)
{
    *address = active;
    return (NNResult){ ac_status };
}

int netconf_init(void) { ++opens; return init_status; }
int netconf_close(void) { ++closes; return 0; }
int netconf_get_assigned_address(NetConfInterfaceType i, uint32_t *address)
{
    assert(i < 2);
    *address = addresses[i];
    return address_status[i];
}
int netconf_get_assigned_subnet(NetConfInterfaceType i, uint32_t *mask)
{
    assert(i < 2 && addresses[i] == active && !address_status[i]);
    ++mask_reads[i];
    *mask = masks[i];
    return mask_status[i];
}

static void test_network(void)
{
    IpNetwork net;
    const uint8_t zero[4] = {0};
    assert(!ip_platform_local(NULL));
    active = addresses[0] = htonl(0xc0a8067bu);
    masks[0] = htonl(0xfffffe00u);
    assert(ip_platform_local(&net));
    assert(!memcmp(net.local, (uint8_t[]){192,168,6,123}, 4));
    assert(!memcmp(net.mask, (uint8_t[]){255,255,254,0}, 4));
    assert(ip_prefix_bits(&net) == 23 && mask_reads[0] == 1 && !mask_reads[1]);

    active = addresses[1] = htonl(0x0a19d243u);
    masks[1] = htonl(0xfffffff0u);
    assert(ip_platform_local(&net));
    assert(!memcmp(net.local, (uint8_t[]){10,25,210,67}, 4));
    assert(ip_prefix_bits(&net) == 28 && mask_reads[0] == 1 && mask_reads[1] == 1);
    mask_status[1] = -1;
    assert(ip_platform_local(&net) && !memcmp(net.mask, zero, 4));
    mask_status[1] = 0;
    masks[1] = htonl(0xff00ff00u);
    assert(ip_platform_local(&net) && !memcmp(net.mask, zero, 4));
    address_status[1] = -1;
    assert(ip_platform_local(&net) && !memcmp(net.mask, zero, 4));
    assert(opens == 5 && closes == 5 && mask_reads[1] == 3);

    init_status = -1;
    assert(ip_platform_local(&net) && !memcmp(net.mask, zero, 4));
    assert(!memcmp(net.local, (uint8_t[]){10,25,210,67}, 4));
    ac_status = -1;
    assert(!ip_platform_local(&net));
    assert(!memcmp(net.local, zero, 4) && !memcmp(net.mask, zero, 4));
    ac_status = 0;
    active = 0;
    assert(!ip_platform_local(&net));
    active = UINT32_MAX;
    assert(!ip_platform_local(&net));
    assert(opens == 6 && closes == 5);
}

int main(void)
{
    test_gamepad();
    test_extensions();
    test_mixed_motion();
    test_network();
    puts("IP platform: single menu poll, touch validity, controller mapping and local network passed");
    return 0;
}
