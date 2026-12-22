// SPDX-License-Identifier: GPL-3.0-or-later
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "steam_pad.h"
#include "profile.h"

static void test_pad(void) {
    static const uint32_t buttons[] = {
        VPAD_BUTTON_A, VPAD_BUTTON_B, VPAD_BUTTON_X, VPAD_BUTTON_Y,
        VPAD_BUTTON_MINUS, VPAD_BUTTON_HOME, VPAD_BUTTON_PLUS,
        VPAD_BUTTON_STICK_L, VPAD_BUTTON_STICK_R, VPAD_BUTTON_L, VPAD_BUTTON_R,
        VPAD_BUTTON_UP, VPAD_BUTTON_DOWN, VPAD_BUTTON_LEFT, VPAD_BUTTON_RIGHT
    };
    for (unsigned i = 0; i < sizeof buttons / sizeof *buttons; ++i) {
        VPADStatus v = {.hold = buttons[i]};
        sl_gamepad p = steam_map(&v, false);
        assert(p.buttons == (1u << i));
        p = steam_map(&v, true);
        unsigned swapped = i < 4 ? (i ^ 1u) : i;
        assert(p.buttons == (1u << swapped));
    }
    VPADStatus v = {.hold = VPAD_BUTTON_ZL | VPAD_BUTTON_ZR,
                    .leftStick = {0.5f, 1.0f}, .rightStick = {-1.0f, -0.5f}};
    sl_gamepad p = steam_map(&v, false);
    assert(p.buttons == 0);
    assert(p.axes[0] == 16383 && p.axes[1] == -32767);
    assert(p.axes[2] == -32767 && p.axes[3] == 16383);
    assert(p.axes[4] == 32767 && p.axes[5] == 32767);
    v.hold = VPAD_BUTTON_ZL;
    p = steam_map(&v, false);
    assert(p.axes[4] == 32767 && p.axes[5] == 0);
    v.hold = VPAD_BUTTON_ZR;
    p = steam_map(&v, false);
    assert(p.axes[4] == 0 && p.axes[5] == 32767);
    memset(&v, 0, sizeof v);
    p = steam_map(&v, false);
    assert(p.buttons == 0);
    for (unsigned i = 0; i < 6; ++i) assert(p.axes[i] == 0);
    assert(steam_axis(2.0f) == 32767 && steam_axis(-2.0f) == -32767);
    assert(steam_axis(NAN) == 0 && steam_axis(INFINITY) == 0 && steam_axis(-INFINITY) == 0);
    v.hold = VPAD_BUTTON_SYNC | VPAD_BUTTON_TV;
    assert(steam_map(&v, false).buttons == 0);
}

static void test_addresses(void) {
    static const char *valid[] = {"10.0.0.0", "10.255.255.255", "172.16.0.0", "172.31.255.255", "192.168.1.1"};
    static const char *invalid[] = {"", "8.8.8.8", "172.15.255.255", "172.32.0.0", "192.169.0.1", "10.0.0", "10.0.0.1.2", "10.00.0.1", "10.256.0.1", "10.-1.0.1", "10.0.0.1 ", " 10.0.0.1"};
    assert(!sl_lan_address(NULL));
    for (unsigned i = 0; i < sizeof valid / sizeof *valid; ++i) assert(sl_lan_address(valid[i]));
    for (unsigned i = 0; i < sizeof invalid / sizeof *invalid; ++i) assert(!sl_lan_address(invalid[i]));
}

static void write_profile(const char *path, const uint8_t *data, size_t n) {
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(data, 1, n, f) == n && fclose(f) == 0);
}

static void test_profile(const char *path) {
    uint8_t data[57] = {0};
    memcpy(data, "WUSTEAM1", 8);
    put_le64(data + 8, UINT64_C(0x0123456789abcdef));
    put_le64(data + 16, UINT64_C(0xfedcba9876543210));
    for (unsigned i = 0; i < 32; ++i) data[24 + i] = (uint8_t)(i + 1);
    sl_config cfg = {.host = "preserved", .width = 1280};
    write_profile(path, data, 56);
    assert(sl_load_profile(path, &cfg));
    assert(cfg.device_id == UINT64_C(0x0123456789abcdef));
    assert(cfg.steamid == UINT64_C(0xfedcba9876543210));
    assert(cfg.secret_len == 32 && !memcmp(cfg.secret, data + 24, 32));
    assert(!strcmp(cfg.host, "preserved") && cfg.width == 1280);
    sl_config before = cfg;
    for (size_t n = 0; n < 56; ++n) {
        write_profile(path, data, n);
        assert(!sl_load_profile(path, &cfg));
        assert(!memcmp(&cfg, &before, sizeof cfg));
    }
    write_profile(path, data, sizeof data);
    assert(!sl_load_profile(path, &cfg));
    assert(!memcmp(&cfg, &before, sizeof cfg));
    data[0] ^= 1;
    write_profile(path, data, 56);
    assert(!sl_load_profile(path, &cfg));
    data[0] ^= 1;
    memset(data + 8, 0, 8);
    write_profile(path, data, 56);
    assert(!sl_load_profile(path, &cfg));
    assert(!memcmp(&cfg, &before, sizeof cfg));
    assert(remove(path) == 0);
    assert(!sl_load_profile(path, &cfg));
    assert(!memcmp(&cfg, &before, sizeof cfg));
}

int main(int argc, char **argv) {
    assert(argc == 2);
    test_pad();
    test_addresses();
    test_profile(argv[1]);
    puts("steam pad and profile tests passed");
    return 0;
}
