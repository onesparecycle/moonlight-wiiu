// procui implementation based on <https://github.com/devkitPro/wut/blob/master/libraries/libwhb/src/proc.c>
// we need to use a custom one to handle home button input properly

#include "wiiu.h"

#include <coreinit/foreground.h>
#include <coreinit/title.h>
#include <coreinit/systeminfo.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>

#define HBL_TITLE_ID (0x0005000013374842)
#define MII_MAKER_JPN_TITLE_ID (0x000500101004A000)
#define MII_MAKER_USA_TITLE_ID (0x000500101004A100)
#define MII_MAKER_EUR_TITLE_ID (0x000500101004A200)

// The HOME callback can run on a ProcUI worker thread.
static _Atomic int running = 0;
static _Atomic int homeEnabled = 1;
static int fromHBL = 0;
static bool procInitialized = false;

static uint32_t procSaveCallback(void* context)
{
   OSSavesDone_ReadyToRelease();
   return 0;
}

static uint32_t procHomeButtonDenied(void* context)
{
    if (fromHBL && homeEnabled) {
        wiiu_proc_stop_running();
    }

    return 0;
}

void wiiu_proc_init(void)
{
    uint64_t titleID = OSGetTitleID();
    fromHBL = titleID == HBL_TITLE_ID ||
              titleID == MII_MAKER_JPN_TITLE_ID ||
              titleID == MII_MAKER_USA_TITLE_ID ||
              titleID == MII_MAKER_EUR_TITLE_ID;
    homeEnabled = 1;
    OSEnableHomeButtonMenu(fromHBL ? FALSE : TRUE);

    running = 1;
    ProcUIInitEx(&procSaveCallback, NULL);
    procInitialized = true;

    wiiu_proc_register_home_callback();
}

int wiiu_proc_uses_hbl_return(void)
{
    return fromHBL;
}

// Both the message pump and startup failures can reach shutdown first.
static void finishProcUI(void)
{
    if (procInitialized) {
        procInitialized = false;
        ProcUIShutdown();
    }
}

void wiiu_proc_shutdown(void)
{
    running = 0;
    finishProcUI();

    // If we're running from Homebrew Launcher we must do a SYSRelaunchTitle to
    // correctly return to HBL.
    if (fromHBL) {
        fromHBL = 0;
        SYSRelaunchTitle(0, NULL);
    }
}

void wiiu_proc_register_home_callback(void)
{
    if (procInitialized && fromHBL) {
        ProcUIRegisterCallback(PROCUI_CALLBACK_HOME_BUTTON_DENIED, &procHomeButtonDenied, NULL, 100);
    }
}

int wiiu_proc_running(void)
{
    if (!procInitialized) {
        return false;
    }

    ProcUIStatus status = ProcUIProcessMessages(TRUE);
    if (status == PROCUI_STATUS_EXITING) {
        running = false;
    }
    else if (status == PROCUI_STATUS_RELEASE_FOREGROUND) {
        ProcUIDrawDoneRelease();
    }

    if (!running) {
        finishProcUI();
        return false;
    }

    return true;
}

void wiiu_proc_stop_running(void)
{
    if (fromHBL) {
        running = false;
    }
    else {
        SYSLaunchMenu();
    }
}

void wiiu_proc_set_home_enabled(int enabled)
{
    if (fromHBL) {
        homeEnabled = enabled;
    }
    else {
        OSEnableHomeButtonMenu(enabled);
    }
}
