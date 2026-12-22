#include "touch.h"

static struct {
  uint16_t x, y;
  bool active, dragging;
} touch;

void wiiu_direct_touch_reset(void) {
  touch.active = false;
  touch.dragging = false;
}

void wiiu_direct_touch(mouse_modes mode, int slop, bool contact, bool valid,
                       uint16_t x, uint16_t y) {
  if (!contact) {
    if (!touch.active) return;
    if (mode == MOUSE_MODE_ABSOLUTE)
      LiSendMouseButtonEvent(BUTTON_ACTION_RELEASE, BUTTON_LEFT);
    else
      LiSendTouchEvent(LI_TOUCH_EVENT_UP, 0, (float)touch.x / TOUCH_WIDTH,
                       (float)touch.y / TOUCH_HEIGHT, 0, 0, 0, 0);
    wiiu_direct_touch_reset();
    return;
  }
  if (!valid) return;

  if (mode == MOUSE_MODE_ABSOLUTE) {
    if (!touch.active) {
      touch.x = x;
      touch.y = y;
      touch.dragging = slop == 0;
      LiSendMousePositionEvent(x, y, TOUCH_WIDTH, TOUCH_HEIGHT);
      LiSendMouseButtonEvent(BUTTON_ACTION_PRESS, BUTTON_LEFT);
    } else {
      if (!touch.dragging) {
        int64_t dx = (int)x - touch.x;
        int64_t dy = (int)y - touch.y;
        if (dx * dx + dy * dy <= slop * slop) return;
        touch.dragging = true;
      }
      LiSendMousePositionEvent(x, y, TOUCH_WIDTH, TOUCH_HEIGHT);
    }
  } else {
    touch.x = x;
    touch.y = y;
    LiSendTouchEvent(touch.active ? LI_TOUCH_EVENT_MOVE : LI_TOUCH_EVENT_DOWN,
                     0, (float)x / TOUCH_WIDTH, (float)y / TOUCH_HEIGHT, 0, 0, 0, 0);
  }
  touch.active = true;
}
