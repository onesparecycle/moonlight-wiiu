#include "menu_touch.h"
#include "quick.h"
#include "../config.h"
#include "wiiu.h"
#include "metrics.h"
#include "dsu_pad.h"
#include "steam_pad.h"
#include "touch.h"
#include "dsu_server.h"
#include <string.h>
#include <stdatomic.h>

#include <malloc.h>

#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>

#define millis() OSTicksToMilliseconds(OSGetSystemTime())

int disable_gamepad = 0;
int swap_buttons = 0;
mouse_modes mouse_mode = MOUSE_MODE_RELATIVE;

static char lastTouched = 0;

static uint16_t last_x = 0;
static uint16_t last_y = 0;

#define TAP_MILLIS 100
#define DRAG_DISTANCE 10
static uint64_t touchDownMillis = 0;

static _Atomic int thread_running;
static OSThread inputThread;
static uint8_t* inputStack;
static atomic_uint rumbleCommand;

void wiiu_reset_rumble(void)
{
  atomic_store(&rumbleCommand, 0);
}

// Network thread: coalesce rapid strength changes. Bit 16 marks a new
// command, so the input worker can distinguish silence from no update.
void wiiu_rumble(unsigned short controllerNumber, unsigned short lowFreqMotor,
                 unsigned short highFreqMotor)
{
  if (controllerNumber == 0 && media_config.rumble && !media_config.viewonly && !disable_gamepad) {
    unsigned level = lowFreqMotor > highFreqMotor ? lowFreqMotor : highFreqMotor;
    atomic_store(&rumbleCommand, 0x10000u | level);
  }
}

static void update_rumble(void)
{
  unsigned command = atomic_exchange(&rumbleCommand, 0);
  if (!command)
    return;
  unsigned level = command & 0xffff;
  if (!level) {
    VPADStopMotor(VPAD_CHAN_0);
    return;
  }
  // One binary motor, four duty cycles. The 120-bit pattern expires after
  // a second even if no subsequent stop command arrives from the host.
  static uint8_t pattern[15];
  uint8_t duty = level < 16384 ? 0x88 : level < 32768 ? 0xaa : level < 49152 ? 0xee : 0xff;
  memset(pattern, duty, sizeof(pattern));
  int result = VPADControlMotor(VPAD_CHAN_0, pattern, 120);
  if (result < 0)
    metrics_event("rumble_error", result);
}

typedef struct {
  uint64_t home, chord;
} exit_timers_t;

typedef struct {
  uint64_t sent;
  short mask;
  int flags;
  uint8_t lt, rt;
  short lx, ly, rx, ry;
} pad_snapshot_t;

static pad_snapshot_t snapshots[4];
static exit_timers_t exitTimers[5];
static int kpadSlot[4];
static short activeMask;
static uint64_t nextProbe;
int wiiu_adaptive_poll;
static uint64_t fresh_at, fast_until;
static bool pad_live;

static bool pad_timed_out(bool fresh, uint64_t now)
{
  if (fresh) {
    if (pad_live && now - fresh_at > 25)
      metrics_event("pad_gap_ms", (int)(now - fresh_at));
    fresh_at = now;
    pad_live = true;
  } else if (pad_live && now - fresh_at >= 100) {
    pad_live = false;
    exitTimers[0] = (exit_timers_t){0};
    metrics_event("pad_release_ms", (int)(now - fresh_at));
    return true;
  }
  return false;
}

static bool request_exit(unsigned channel, bool home, bool chord)
{
  uint64_t now = millis();
  exit_timers_t* timer = &exitTimers[channel];
  if (!home || !timer->home)
    timer->home = home ? now : 0;
  if (!chord || !timer->chord)
    timer->chord = chord ? now : 0;
  if ((home && now - timer->home >= 3000) || (chord && now - timer->chord >= 750)) {
    state = STATE_STOP_STREAM;
    return true;
  }
  return false;
}

// Preserve every sampled transition. Refresh an unchanged report every 50 ms
// rather than filling the network queue with identical fast-poll samples.
static void send_pad(short slot, int flags, uint8_t lt, uint8_t rt,
                     short lx, short ly, short rx, short ry)
{
  if (media_config.viewonly)
    return;
  uint64_t now = millis();
  pad_snapshot_t* prev = &snapshots[slot];
  if (now - prev->sent < 50 && prev->mask == activeMask && prev->flags == flags &&
      prev->lt == lt && prev->rt == rt && prev->lx == lx && prev->ly == ly &&
      prev->rx == rx && prev->ry == ry)
    return;
  if (LiSendMultiControllerEvent(slot, activeMask, flags, lt, rt, lx, ly, rx, ry) == 0)
    *prev = (pad_snapshot_t){now, activeMask, flags, lt, rt, lx, ly, rx, ry};
}

// Assign player numbers by attachment, not by whether this poll had a fresh
// sample. At 4 ms intervals 'no sample' is commonplace and is not a disconnect.
static short probe_slots(int* slots)
{
  int next = !disable_gamepad;
  for (int i = 0; i < 4; ++i) {
    WPADExtensionType type;
    slots[i] = -1;
    if (next < 4 && WPADProbe((WPADChan)i, &type) == 0 &&
        (type == WPAD_EXT_PRO_CONTROLLER || type == WPAD_EXT_CLASSIC ||
         type == WPAD_EXT_MPLUS_CLASSIC))
      slots[i] = next++;
  }
  return next;
}

static void refresh_slots(void)
{
  uint64_t now = millis();
  if (now < nextProbe)
    return;
  nextProbe = now + 250;
  short oldMask = activeMask;
  int count = probe_slots(kpadSlot);
  activeMask = (1 << count) - 1;
  if (oldMask != activeMask && !media_config.viewonly) {
    for (short i = count; i < 4; ++i) {
      if (oldMask & (1 << i))
        LiSendMultiControllerEvent(i, activeMask, 0, 0, 0, 0, 0, 0, 0);
    }
  }
  for (int i = 0; i < 4; ++i)
    if (kpadSlot[i] < 0)
      exitTimers[i + 1] = (exit_timers_t){0};
}

static void handleRelativeTouch(VPADTouchData touch) {
  // Just pressed (run this twice to allow touch position to settle)
  if (lastTouched < 2 && touch.touched) {
    touchDownMillis = millis();
    last_x = touch.x;
    last_y = touch.y;

    lastTouched++;
    return; // We can't do much until we wait for a few hundred milliseconds
            // since we don't know if it's a tap, a tap-and-hold, or a drag
  }

  // Just released
  if (lastTouched && !touch.touched) {
    if (millis() - touchDownMillis < TAP_MILLIS) {
      LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, BUTTON_LEFT);
      LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
    }
  }

  if (touch.touched) {
    // Holding & dragging screen, not just tapping
    if (millis() - touchDownMillis > TAP_MILLIS || touchDownMillis == 0) {
      if (touch.x != last_x || touch.y != last_y) // Don't send extra data if we don't need to
        LiSendMouseMoveEvent(touch.x - last_x, touch.y - last_y);
      last_x = touch.x;
      last_y = touch.y;
    } else {
      if (touch.x - last_x < -10 || touch.x - last_x > 10) touchDownMillis=0;
      if (touch.y - last_y < -10 || touch.y - last_y > 10) touchDownMillis=0;
      int16_t diff_x = touch.x - last_x;
      int16_t diff_y = touch.y - last_y;
      if (diff_x < 0) diff_x = -diff_x;
      if (diff_y < 0) diff_y = -diff_y;
      if (diff_x + diff_y > DRAG_DISTANCE) touchDownMillis = 0;
    }
  }

  lastTouched = touch.touched ? lastTouched : 0; // Keep value unless released
}

// Only the input worker reads VPAD. Never open a DSU socket for a
// normal Moonlight stream. The session owner joins us before close.
static bool relay, relay_motion;
static uint64_t relay_fresh_us;

bool wiiu_start_dsu(const char *host, bool motion)
{
  if (disable_gamepad || !dsu_open(host)) return false;
  dsu_pad_reset();
  relay_fresh_us = 0;
  relay_motion = motion;
  relay = true;
  return true;
}

void wiiu_stop_dsu(void)
{
  if (!relay) return;
  dsu_close(metrics_us());
  dsu_pad_reset();
  relay = relay_motion = false;
}

static void relay_poll(const VPADStatus *vpad)
{
  uint64_t now = metrics_us();
  if (vpad) {
    DsuSample sample;
    dsu_pad_sample(&sample, vpad, relay_motion);
    relay_fresh_us = now;
    dsu_tick(&sample, now);
  } else {
    if (now - relay_fresh_us >= 100000) dsu_pad_reset();
    dsu_tick(NULL, now);
  }
}

void wiiu_input_init(void)
{
	KPADInit();
	WPADEnableURCC(1);
}

static sl_session *steam_owner;
static uint64_t steam_fresh;
static bool steam_zr_armed;

void wiiu_steam_input(sl_session *owner) {
  steam_owner = owner;
  steam_fresh = 0;
  steam_zr_armed = false;
}

void wiiu_input_update(void) {
  if (media_config.rumble)
    update_rumble();
  if (!steam_owner) refresh_slots();
  VPADStatus vpad;
  VPADReadError err;
  bool fresh = VPADRead(VPAD_CHAN_0, &vpad, 1, &err) > 0 && err == VPAD_READ_SUCCESS;
  metrics_input(fresh);
  if (pad_timed_out(fresh, millis()) && !steam_owner && !relay &&
      !disable_gamepad && !media_config.viewonly) {
    send_pad(0, 0, 0, 0, 0, 0, 0, 0);
    if (mouse_mode != MOUSE_MODE_RELATIVE)
      wiiu_direct_touch(mouse_mode, pointer_slop, false, false, 0, 0);
    lastTouched = 0;
    touchDownMillis = 0;
  }
  if (fresh && wiiu_adaptive_poll && (vpad.hold || vpad.tpNormal.touched ||
      vpad.leftStick.x != 0 || vpad.leftStick.y != 0 ||
      vpad.rightStick.x != 0 || vpad.rightStick.y != 0))
    fast_until = millis() + 500;
  // Consume the panel locally on every route. Neutral reports release
  // earlier button, stick and pointer state, including external controllers.
  if (fresh ? quick_input(vpad.hold, vpad.trigger) : quick_blocked()) {
    memset(exitTimers, 0, sizeof exitTimers);
    if (relay) {
      dsu_pad_reset();
      dsu_tick(&(DsuSample){.lx=128, .ly=128, .rx=128, .ry=128}, metrics_us());
    } else if (steam_owner) {
      if (!disable_gamepad && !media_config.viewonly)
        session_set_gamepad(steam_owner, &(sl_gamepad){0});
      steam_fresh = 0;
    } else if (!media_config.viewonly) {
      for (short i = 0; i < 4; ++i)
        if (activeMask & (1 << i)) send_pad(i, 0, 0, 0, 0, 0, 0, 0);
      if (mouse_mode != MOUSE_MODE_RELATIVE)
        wiiu_direct_touch(mouse_mode, pointer_slop, false, false, 0, 0);
      lastTouched = 0;
      touchDownMillis = 0;
    }
    return;
  }
  if (fresh) {
    const uint32_t combo = VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_MINUS;
    if (request_exit(0, vpad.hold & VPAD_BUTTON_HOME, (vpad.hold & combo) == combo))
      return;
  }
  if (relay) relay_poll(fresh ? &vpad : NULL);
  if (steam_owner) {
    if (!disable_gamepad && !media_config.viewonly) {
      if (fresh) {
        if (!(vpad.hold & VPAD_BUTTON_ZR)) steam_zr_armed = true;
        if (!steam_zr_armed) vpad.hold &= ~VPAD_BUTTON_ZR;
        sl_gamepad report = steam_map(&vpad, swap_buttons);
        session_set_gamepad(steam_owner, &report);
        steam_fresh = metrics_us();
      } else if (steam_fresh && metrics_us() - steam_fresh >= 100000) {
        session_set_gamepad(steam_owner, &(sl_gamepad){0});
        steam_fresh = 0;
      }
    }
    return;
  }
  if (fresh && !disable_gamepad && !media_config.viewonly) {
    uint32_t btns = vpad.hold;
    int buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
    if (swap_buttons) {
      CHECKBTN(VPAD_BUTTON_A,       B_FLAG);
      CHECKBTN(VPAD_BUTTON_B,       A_FLAG);
      CHECKBTN(VPAD_BUTTON_X,       Y_FLAG);
      CHECKBTN(VPAD_BUTTON_Y,       X_FLAG);
    }
    else {
      CHECKBTN(VPAD_BUTTON_A,       A_FLAG);
      CHECKBTN(VPAD_BUTTON_B,       B_FLAG);
      CHECKBTN(VPAD_BUTTON_X,       X_FLAG);
      CHECKBTN(VPAD_BUTTON_Y,       Y_FLAG);
    }
    CHECKBTN(VPAD_BUTTON_UP,      UP_FLAG);
    CHECKBTN(VPAD_BUTTON_DOWN,    DOWN_FLAG);
    CHECKBTN(VPAD_BUTTON_LEFT,    LEFT_FLAG);
    CHECKBTN(VPAD_BUTTON_RIGHT,   RIGHT_FLAG);
    CHECKBTN(VPAD_BUTTON_L,       LB_FLAG);
    CHECKBTN(VPAD_BUTTON_R,       RB_FLAG);
    CHECKBTN(VPAD_BUTTON_STICK_L, LS_CLK_FLAG);
    CHECKBTN(VPAD_BUTTON_STICK_R, RS_CLK_FLAG);
    CHECKBTN(VPAD_BUTTON_PLUS,    PLAY_FLAG);
    CHECKBTN(VPAD_BUTTON_MINUS,   BACK_FLAG);
    CHECKBTN(VPAD_BUTTON_HOME,    SPECIAL_FLAG);
#undef CHECKBTN

    send_pad(0, buttonFlags,
      (vpad.hold & VPAD_BUTTON_ZL) ? 0xFF : 0,
      (vpad.hold & VPAD_BUTTON_ZR) ? 0xFF : 0,
      vpad.leftStick.x * INT16_MAX, vpad.leftStick.y * INT16_MAX,
      vpad.rightStick.x * INT16_MAX, vpad.rightStick.y * INT16_MAX);

    VPADTouchData touch = vpad.tpNormal;
    if (touch.touched && touch.validity == VPAD_VALID)
      VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_1280X720, &touch, &vpad.tpNormal);
    bool contact = vpad.tpNormal.touched != 0;
    bool valid = vpad.tpNormal.validity == VPAD_VALID && touch.validity == VPAD_VALID && touch.touched;
    if (mouse_mode != MOUSE_MODE_RELATIVE) {
      wiiu_direct_touch(mouse_mode, pointer_slop, contact, valid, touch.x, touch.y);
    } else if (!contact || valid) {
      handleRelativeTouch(touch);
    }
  }

  KPADStatus kpad_data;
  for (int i = 0; i < 4; i++) {
    KPADError kpad_err;
    if (kpadSlot[i] < 0)
      continue;
    if (KPADReadEx((KPADChan)i, &kpad_data, 1, &kpad_err) && kpad_err == KPAD_ERROR_OK) {
      if (kpad_data.extensionType == WPAD_EXT_PRO_CONTROLLER) {
        uint32_t btns = kpad_data.pro.hold;
        int buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
        if (swap_buttons) {
          CHECKBTN(WPAD_PRO_BUTTON_A,       B_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_B,       A_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_X,       Y_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_Y,       X_FLAG);
        }
        else {
          CHECKBTN(WPAD_PRO_BUTTON_A,       A_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_B,       B_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_X,       X_FLAG);
          CHECKBTN(WPAD_PRO_BUTTON_Y,       Y_FLAG);
        }
        CHECKBTN(WPAD_PRO_BUTTON_UP,      UP_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_DOWN,    DOWN_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_LEFT,    LEFT_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_RIGHT,   RIGHT_FLAG);
        CHECKBTN(WPAD_PRO_TRIGGER_L,      LB_FLAG);
        CHECKBTN(WPAD_PRO_TRIGGER_R,      RB_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_STICK_L, LS_CLK_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_STICK_R, RS_CLK_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_PLUS,    PLAY_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_MINUS,   BACK_FLAG);
        CHECKBTN(WPAD_PRO_BUTTON_HOME,    SPECIAL_FLAG);
#undef CHECKBTN

        const int combo = LB_FLAG | RB_FLAG | BACK_FLAG;
        if (request_exit(i + 1, buttonFlags & SPECIAL_FLAG, (buttonFlags & combo) == combo))
          return;
        send_pad(kpadSlot[i], buttonFlags,
          (kpad_data.pro.hold & WPAD_PRO_TRIGGER_ZL) ? 0xFF : 0,
          (kpad_data.pro.hold & WPAD_PRO_TRIGGER_ZR) ? 0xFF : 0,
          kpad_data.pro.leftStick.x * INT16_MAX, kpad_data.pro.leftStick.y * INT16_MAX,
          kpad_data.pro.rightStick.x * INT16_MAX, kpad_data.pro.rightStick.y * INT16_MAX);
      }
      else if (kpad_data.extensionType == WPAD_EXT_CLASSIC || kpad_data.extensionType == WPAD_EXT_MPLUS_CLASSIC) {
        uint32_t btns = kpad_data.classic.hold;
        int buttonFlags = 0;
#define CHECKBTN(v, f) if (btns & v) buttonFlags |= f;
        if (swap_buttons) {
          CHECKBTN(WPAD_CLASSIC_BUTTON_A,       B_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_B,       A_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_X,       Y_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_Y,       X_FLAG);
        }
        else {
          CHECKBTN(WPAD_CLASSIC_BUTTON_A,       A_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_B,       B_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_X,       X_FLAG);
          CHECKBTN(WPAD_CLASSIC_BUTTON_Y,       Y_FLAG);
        }
        CHECKBTN(WPAD_CLASSIC_BUTTON_UP,      UP_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_DOWN,    DOWN_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_LEFT,    LEFT_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_RIGHT,   RIGHT_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_L,       LB_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_R,       RB_FLAG);
        // don't have stick buttons on a classic controller
        // CHECKBTN(WPAD_CLASSIC_BUTTON_STICK_L, LS_CLK_FLAG);
        // CHECKBTN(WPAD_CLASSIC_BUTTON_STICK_R, RS_CLK_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_PLUS,    PLAY_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_MINUS,   BACK_FLAG);
        CHECKBTN(WPAD_CLASSIC_BUTTON_HOME,    SPECIAL_FLAG);
#undef CHECKBTN

        const int combo = LB_FLAG | RB_FLAG | BACK_FLAG;
        if (request_exit(i + 1, buttonFlags & SPECIAL_FLAG, (buttonFlags & combo) == combo))
          return;
        send_pad(kpadSlot[i], buttonFlags,
          (kpad_data.classic.hold & WPAD_CLASSIC_BUTTON_ZL) ? 0xFF : 0x00,
          (kpad_data.classic.hold & WPAD_CLASSIC_BUTTON_ZR) ? 0xFF : 0x00,
          kpad_data.classic.leftStick.x * INT16_MAX, kpad_data.classic.leftStick.y * INT16_MAX,
          kpad_data.classic.rightStick.x * INT16_MAX, kpad_data.classic.rightStick.y * INT16_MAX);
      }
    }
  }
}

uint32_t wiiu_input_num_controllers(void)
{
  int slots[4];
  return probe_slots(slots);
}

uint32_t wiiu_input_buttons_triggered(void)
{
  uint32_t btns = 0;

  VPADStatus vpad;
  VPADReadError vpad_err;
  menu_touch_begin_poll();
  int count = VPADRead(VPAD_CHAN_0, &vpad, 1, &vpad_err);
  if (count > 0 && vpad_err == VPAD_READ_SUCCESS) {
    menu_touch_sample(&vpad.tpNormal);
    btns |= vpad.trigger;
  }

  KPADStatus kpad_data = {0};
	KPADError kpad_err;
	for (int i = 0; i < 4; i++) {
		KPADReadEx((KPADChan) i, &kpad_data, 1, &kpad_err);
		if (kpad_err == KPAD_ERROR_OK) {
      if (kpad_data.extensionType == WPAD_EXT_PRO_CONTROLLER) {
#define MAPBTNS(b, v) if (kpad_data.pro.trigger & b) btns |= v;
        MAPBTNS(WPAD_PRO_BUTTON_UP,       VPAD_BUTTON_UP);
        MAPBTNS(WPAD_PRO_BUTTON_LEFT,     VPAD_BUTTON_LEFT);
        MAPBTNS(WPAD_PRO_TRIGGER_ZR,      VPAD_BUTTON_ZR);
        MAPBTNS(WPAD_PRO_BUTTON_X,        VPAD_BUTTON_X);
        MAPBTNS(WPAD_PRO_BUTTON_A,        VPAD_BUTTON_A);
        MAPBTNS(WPAD_PRO_BUTTON_Y,        VPAD_BUTTON_Y);
        MAPBTNS(WPAD_PRO_BUTTON_B,        VPAD_BUTTON_B);
        MAPBTNS(WPAD_PRO_TRIGGER_ZL,      VPAD_BUTTON_ZL);
        MAPBTNS(WPAD_PRO_TRIGGER_R,       VPAD_BUTTON_R);
        MAPBTNS(WPAD_PRO_BUTTON_PLUS,     VPAD_BUTTON_PLUS);
        MAPBTNS(WPAD_PRO_BUTTON_HOME,     VPAD_BUTTON_HOME);
        MAPBTNS(WPAD_PRO_BUTTON_MINUS,    VPAD_BUTTON_MINUS);
        MAPBTNS(WPAD_PRO_TRIGGER_L,       VPAD_BUTTON_L);
        MAPBTNS(WPAD_PRO_BUTTON_DOWN,     VPAD_BUTTON_DOWN);
        MAPBTNS(WPAD_PRO_BUTTON_RIGHT,    VPAD_BUTTON_RIGHT);
        MAPBTNS(WPAD_PRO_BUTTON_STICK_R,  VPAD_BUTTON_STICK_R);
        MAPBTNS(WPAD_PRO_BUTTON_STICK_L,  VPAD_BUTTON_STICK_L);
#undef MAPBTNS
      }
      else if (kpad_data.extensionType == WPAD_EXT_CLASSIC || kpad_data.extensionType == WPAD_EXT_MPLUS_CLASSIC) {
#define MAPBTNS(b, v) if (kpad_data.classic.trigger & b) btns |= v;
        MAPBTNS(WPAD_CLASSIC_BUTTON_UP,     VPAD_BUTTON_UP);
        MAPBTNS(WPAD_CLASSIC_BUTTON_LEFT,   VPAD_BUTTON_LEFT);
        MAPBTNS(WPAD_CLASSIC_BUTTON_ZR,     VPAD_BUTTON_ZR);
        MAPBTNS(WPAD_CLASSIC_BUTTON_X,      VPAD_BUTTON_X);
        MAPBTNS(WPAD_CLASSIC_BUTTON_A,      VPAD_BUTTON_A);
        MAPBTNS(WPAD_CLASSIC_BUTTON_Y,      VPAD_BUTTON_Y);
        MAPBTNS(WPAD_CLASSIC_BUTTON_B,      VPAD_BUTTON_B);
        MAPBTNS(WPAD_CLASSIC_BUTTON_ZL,     VPAD_BUTTON_ZL);
        MAPBTNS(WPAD_CLASSIC_BUTTON_R,      VPAD_BUTTON_R);
        MAPBTNS(WPAD_CLASSIC_BUTTON_PLUS,   VPAD_BUTTON_PLUS);
        MAPBTNS(WPAD_CLASSIC_BUTTON_HOME,   VPAD_BUTTON_HOME);
        MAPBTNS(WPAD_CLASSIC_BUTTON_MINUS,  VPAD_BUTTON_MINUS);
        MAPBTNS(WPAD_CLASSIC_BUTTON_L,      VPAD_BUTTON_L);
        MAPBTNS(WPAD_CLASSIC_BUTTON_DOWN,   VPAD_BUTTON_DOWN);
        MAPBTNS(WPAD_CLASSIC_BUTTON_RIGHT,  VPAD_BUTTON_RIGHT);
#undef MAPBTNS
      }
      else {
        // meh we can't really map a wiimote to gamepad
      }
    }
  }

  return btns;
}

static int input_thread_proc(int argc, const char **argv)
{
  // Keep reads, touch processing, network and metrics calls on our worker,
  // outside alarm callbacks. Skip missed deadlines rather than burst polling.
  const int base_ms = media_config.input_poll_ms;
  OSTime deadline = OSGetSystemTime();
  while (thread_running) {
    wiiu_input_update();
    bool fast = wiiu_adaptive_poll && base_ms > 4 && millis() < fast_until;
    OSTime period = OSMillisecondsToTicks(fast ? 4 : base_ms);
    deadline += period;
    OSTime now = OSGetSystemTime();
    if (deadline <= now)
      deadline = now + period;
    OSSleepTicks(deadline - now);
  }
  return 0;
}

void start_input_thread(void)
{
  memset(snapshots, 0, sizeof(snapshots));
  memset(exitTimers, 0, sizeof(exitTimers));
  nextProbe = activeMask = 0;
  fast_until = 0;
  pad_live = false;
  lastTouched = 0;
  wiiu_direct_touch_reset();
  touchDownMillis = 0;
  const int stack_size = 512 * 1024;
  inputStack = memalign(16, stack_size);
  if (!inputStack || !OSCreateThread(&inputThread, input_thread_proc, 0, NULL,
                                    inputStack + stack_size, stack_size,
                                    0x10, OS_THREAD_ATTRIB_AFFINITY_ANY)) {
    free(inputStack);
    inputStack = NULL;
    metrics_event("input_thread_error", 1);
    state = STATE_STOP_STREAM;
    return;
  }
  metrics_event("input_poll_ms", media_config.input_poll_ms);
  metrics_event("rumble", media_config.rumble && !media_config.viewonly && !disable_gamepad);
  thread_running = 1;
  OSSetThreadName(&inputThread, "PadInput");
  OSResumeThread(&inputThread);
}

void stop_input_thread(void)
{
  if (!inputStack)
    return;
  thread_running = 0;
  OSJoinThread(&inputThread, NULL);
  if (media_config.rumble && !disable_gamepad && !media_config.viewonly)
    VPADStopMotor(VPAD_CHAN_0);
  free(inputStack);
  inputStack = NULL;
}
