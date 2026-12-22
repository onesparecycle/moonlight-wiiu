// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_platform.h"
#include "ip_wheel.h"

#include <math.h>
#include <nn/ac/ac_c.h>
#include <nsysnet/netconfig.h>
#include <padscore/kpad.h>
#include <string.h>
#include <vpad/input.h>

static IpPlatformInput sample;
static int motion_source = -1;
static uint32_t motion_ms;

IpPlatformInput ip_platform_input(void)
{
    return sample;
}

static void merge_pad(int source, float x, float y, uint32_t hold, uint32_t pressed)
{
    const uint32_t triggers = VPAD_BUTTON_ZL | VPAD_BUTTON_ZR;
    const uint32_t controls = triggers | VPAD_BUTTON_UP | VPAD_BUTTON_DOWN |
        VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT | VPAD_BUTTON_L | VPAD_BUTTON_R;
    // Keep both axes from one controller, with the GamePad winning ties.
    float strength = fmaxf(fabsf(x), fabsf(y));
    bool stronger = strength > fmaxf(fabsf(sample.stick_x), fabsf(sample.stick_y));
    if (stronger) {
        sample.stick_x = x;
        sample.stick_y = y;
    }
    sample.hold |= hold;

    // An idle second pad cannot release another pad's trigger or stick just
    // because that pad skipped a packet. Keep only the source and time, never
    // replay an old input. An actual new edit can always take over.
    if ((hold & triggers) || (!(sample.hold & triggers) && stronger && strength > IP_WHEEL_NEUTRAL)) {
        motion_source = source;
        motion_ms = sample.ms;
    } else if (motion_source == source) {
        motion_source = -1;
    }
    if (motion_source < 0 || motion_source == source || ((hold | pressed) & controls))
        sample.fresh = true;
}

void ip_platform_begin(uint32_t ms, const VPADStatus *gamepad)
{
    sample = (IpPlatformInput){ .ms = ms };
    if (ms - motion_ms > IP_WHEEL_MAX_GAP_MS) motion_source = -1;
    if (!gamepad) return;
    sample.touch_fresh = true;
    merge_pad(0, gamepad->leftStick.x, gamepad->leftStick.y, gamepad->hold, gamepad->trigger);

    const VPADTouchData *raw = &gamepad->tpNormal;
    sample.touched = raw->touched != 0;
    if (!sample.touched || raw->validity != VPAD_VALID) return;
    VPADTouchData point = {0};
    VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720, &point, raw);
    if (!point.touched || point.validity != VPAD_VALID || point.x >= 1280 || point.y >= 720)
        return;
    sample.valid = true;
    sample.x = point.x;
    sample.y = point.y;
}

// Map both edges and holds through the same table. The two extensions use
// different WUT names for the triggers and only Pro has clickable sticks.
static const struct {
    uint32_t pro, classic, vpad;
} buttons[] = {
    { WPAD_PRO_BUTTON_UP,      WPAD_CLASSIC_BUTTON_UP,    VPAD_BUTTON_UP },
    { WPAD_PRO_BUTTON_LEFT,    WPAD_CLASSIC_BUTTON_LEFT,  VPAD_BUTTON_LEFT },
    { WPAD_PRO_BUTTON_DOWN,    WPAD_CLASSIC_BUTTON_DOWN,  VPAD_BUTTON_DOWN },
    { WPAD_PRO_BUTTON_RIGHT,   WPAD_CLASSIC_BUTTON_RIGHT, VPAD_BUTTON_RIGHT },
    { WPAD_PRO_BUTTON_A,       WPAD_CLASSIC_BUTTON_A,     VPAD_BUTTON_A },
    { WPAD_PRO_BUTTON_B,       WPAD_CLASSIC_BUTTON_B,     VPAD_BUTTON_B },
    { WPAD_PRO_BUTTON_X,       WPAD_CLASSIC_BUTTON_X,     VPAD_BUTTON_X },
    { WPAD_PRO_BUTTON_Y,       WPAD_CLASSIC_BUTTON_Y,     VPAD_BUTTON_Y },
    { WPAD_PRO_TRIGGER_ZL,     WPAD_CLASSIC_BUTTON_ZL,    VPAD_BUTTON_ZL },
    { WPAD_PRO_TRIGGER_ZR,     WPAD_CLASSIC_BUTTON_ZR,    VPAD_BUTTON_ZR },
    { WPAD_PRO_TRIGGER_L,      WPAD_CLASSIC_BUTTON_L,     VPAD_BUTTON_L },
    { WPAD_PRO_TRIGGER_R,      WPAD_CLASSIC_BUTTON_R,     VPAD_BUTTON_R },
    { WPAD_PRO_BUTTON_PLUS,    WPAD_CLASSIC_BUTTON_PLUS,  VPAD_BUTTON_PLUS },
    { WPAD_PRO_BUTTON_HOME,    WPAD_CLASSIC_BUTTON_HOME,  VPAD_BUTTON_HOME },
    { WPAD_PRO_BUTTON_MINUS,   WPAD_CLASSIC_BUTTON_MINUS, VPAD_BUTTON_MINUS },
    { WPAD_PRO_BUTTON_STICK_R, 0,                         VPAD_BUTTON_STICK_R },
    { WPAD_PRO_BUTTON_STICK_L, 0,                         VPAD_BUTTON_STICK_L },
};

uint32_t ip_platform_extension(int channel, const KPADStatus *pad)
{
    if (pad->error != KPAD_ERROR_OK) return 0;
    bool pro = pad->extensionType == WPAD_EXT_PRO_CONTROLLER;
    if (!pro && pad->extensionType != WPAD_EXT_CLASSIC &&
        pad->extensionType != WPAD_EXT_MPLUS_CLASSIC)
        return 0;

    KPADVec2D stick = pro ? pad->pro.leftStick : pad->classic.leftStick;
    uint32_t hold = pro ? pad->pro.hold : pad->classic.hold;
    uint32_t trigger = pro ? pad->pro.trigger : pad->classic.trigger;
    uint32_t pressed = 0, held = 0;
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; ++i) {
        uint32_t mask = pro ? buttons[i].pro : buttons[i].classic;
        if (hold & mask) held |= buttons[i].vpad;
        if (trigger & mask) pressed |= buttons[i].vpad;
    }
    merge_pad(channel + 1, stick.x, stick.y, held, pressed);
    return pressed;
}

bool ip_platform_local(IpNetwork *network)
{
    if (!network) return false;
    *network = (IpNetwork){0};

    // WUT's socket runtime owns AC initialization and shutdown. Its assigned
    // address is already in network byte order, just like an in_addr.
    uint32_t address = 0;
    if (NNResult_IsFailure(ACGetAssignedAddress(&address)) || !address || address == UINT32_MAX)
        return false;
    memcpy(network->local, &address, sizeof address);

    // Ask only about the active assignment. A saved profile can contain an
    // old static mask even when the current address was acquired via DHCP.
    if (netconf_init() < 0) return true;
    const NetConfInterfaceType interfaces[] = {
        NET_CONF_INTERFACE_TYPE_WIFI, NET_CONF_INTERFACE_TYPE_ETHERNET
    };
    for (size_t i = 0; i < sizeof interfaces / sizeof interfaces[0]; ++i) {
        uint32_t assigned = 0, mask = 0;
        if (netconf_get_assigned_address(interfaces[i], &assigned) == 0 &&
            assigned == address && netconf_get_assigned_subnet(interfaces[i], &mask) == 0) {
            memcpy(network->mask, &mask, sizeof mask);
            if (ip_prefix_bits(network) < 0)
                memset(network->mask, 0, sizeof network->mask);
            break;
        }
    }
    netconf_close();
    return true;
}
