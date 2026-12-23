// SPDX-License-Identifier: GPL-3.0-or-later
#include "wiiu.h"
#include <assert.h>
#include <string.h>

enum { FALSE = 0, TRUE = 1, PROCUI_CALLBACK_HOME_BUTTON_DENIED };
typedef enum {
    PROCUI_STATUS_IN_FOREGROUND, PROCUI_STATUS_IN_BACKGROUND,
    PROCUI_STATUS_RELEASE_FOREGROUND, PROCUI_STATUS_EXITING
} ProcUIStatus;
typedef uint32_t (*Callback)(void *);

static uint64_t title_id;
static ProcUIStatus status;
static Callback save, denied;
static int os_home = TRUE, saves, releases, shutdowns, menus, relaunches;

static uint64_t OSGetTitleID(void) { return title_id; }
static int OSEnableHomeButtonMenu(int enabled) { os_home = enabled; return TRUE; }
static void OSSavesDone_ReadyToRelease(void) { saves++; }
static void ProcUIInitEx(Callback cb, void *arg) {
    assert(!save && cb && !arg);
    save = cb;
}
static void ProcUIRegisterCallback(int type, Callback cb, void *arg, uint32_t priority) {
    assert(save && type == PROCUI_CALLBACK_HOME_BUTTON_DENIED);
    assert(!denied && cb && !arg && priority == 100);
    denied = cb;
}
static ProcUIStatus ProcUIProcessMessages(int block) {
    assert(save && block == TRUE);
    return status;
}
static void ProcUIDrawDoneRelease(void) {
    assert(status == PROCUI_STATUS_RELEASE_FOREGROUND);
    releases++;
}
static void ProcUIShutdown(void) {
    assert(save);
    save = denied = NULL;
    shutdowns++;
}
static void SYSLaunchMenu(void) { assert(save); menus++; }
static void SYSRelaunchTitle(uint32_t argc, char **argv) {
    assert(!save && shutdowns > relaunches && argc == 0 && !argv);
    relaunches++;
}

#include "proc.c"

static void finish(int expected_shutdowns, int expected_relaunches) {
    wiiu_proc_shutdown();
    assert(shutdowns == expected_shutdowns && relaunches == expected_relaunches);
    assert(!wiiu_proc_running()); // No ProcUI calls after shutdown.
    wiiu_proc_shutdown();
    assert(shutdowns == expected_shutdowns && relaunches == expected_relaunches);
}

static void reinit(void) {
    wiiu_proc_set_home_enabled(0);
    finish(1, 1);
    // A previous stream must not leave the next title's HOME shortcut disabled.
    title_id = 0x000500101004A000ULL;
    wiiu_proc_init();
    assert(wiiu_proc_uses_hbl_return() && denied && !os_home && wiiu_proc_running());
    assert(denied(NULL) == 0 && !wiiu_proc_running());
    finish(2, 2);

    title_id = 0x000500101004A300ULL;
    wiiu_proc_init();
    assert(!wiiu_proc_uses_hbl_return() && !denied && os_home && wiiu_proc_running());
    finish(3, 2);
}

int main(int argc, char **argv) {
    assert(argc == 3);
    // Keep title IDs independent of the constants in proc.c.
    if (!strcmp(argv[1], "hbl")) title_id = 0x0005000013374842ULL;
    else if (!strcmp(argv[1], "jp")) title_id = 0x000500101004A000ULL;
    else if (!strcmp(argv[1], "us")) title_id = 0x000500101004A100ULL;
    else if (!strcmp(argv[1], "eu")) title_id = 0x000500101004A200ULL;
    else { assert(!strcmp(argv[1], "ordinary")); title_id = 0x000500101004A300ULL; }

    bool launcher = strcmp(argv[1], "ordinary") != 0;
    wiiu_proc_init();
    assert(wiiu_proc_uses_hbl_return() == launcher);
    assert(save && (denied != NULL) == launcher && os_home == !launcher);
    if (!strcmp(argv[2], "early")) {
        // WHBGfxInit failed before main entered the message loop.
        finish(1, launcher);
        return 0;
    }
    if (!strcmp(argv[2], "reinit")) {
        reinit();
        return 0;
    }
    assert(wiiu_proc_running());
    assert(save(NULL) == 0 && saves == 1);
    status = PROCUI_STATUS_RELEASE_FOREGROUND;
    assert(wiiu_proc_running() && releases == 1);
    status = PROCUI_STATUS_IN_FOREGROUND;
    assert(wiiu_proc_running() && releases == 1);

    wiiu_proc_set_home_enabled(0);
    assert(!os_home);
    if (launcher) assert(denied(NULL) == 0);
    assert(wiiu_proc_running() && !menus && !shutdowns && !relaunches);

    if (!strcmp(argv[2], "system")) {
        // The system can terminate an active stream even with HOME disabled.
        status = PROCUI_STATUS_EXITING;
        assert(!wiiu_proc_running());
        wiiu_proc_set_home_enabled(1);
        assert(!menus);
    } else {
        assert(!strcmp(argv[2], "user"));
        wiiu_proc_set_home_enabled(1);
        if (launcher) {
            assert(!os_home && denied(NULL) == 0 && !menus);
        } else {
            assert(os_home);
            wiiu_proc_stop_running();
            assert(menus == 1 && wiiu_proc_running());
            status = PROCUI_STATUS_EXITING;
        }
        assert(!wiiu_proc_running());
    }
    assert(os_home == !launcher && shutdowns == 1 && !relaunches);
    assert(!wiiu_proc_running());
    finish(1, launcher);
    return 0;
}
