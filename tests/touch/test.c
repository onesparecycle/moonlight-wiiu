#include "touch.h"
#include <assert.h>
#include <stdio.h>

enum { POSITION, PRESS, RELEASE, DOWN, MOVE, UP };
static struct { int kind; float x, y; } events[16];
static unsigned count;

static int record(int kind, float x, float y) {
  assert(count < sizeof(events) / sizeof(events[0]));
  events[count].kind = kind;
  events[count].x = x;
  events[count].y = y;
  ++count;
  return 0;
}

int LiSendMousePositionEvent(short x, short y, short width, short height) {
  assert(width == 1280 && height == 720);
  return record(POSITION, x, y);
}

int LiSendMouseButtonEvent(char action, int button) {
  assert(button == BUTTON_LEFT);
  assert(action == BUTTON_ACTION_PRESS || action == BUTTON_ACTION_RELEASE);
  return record(action == BUTTON_ACTION_PRESS ? PRESS : RELEASE, 0, 0);
}

int LiSendTouchEvent(uint8_t kind, uint32_t id, float x, float y, float pressure,
                     float major, float minor, uint16_t rotation) {
  assert(id == 0 && pressure == 0 && major == 0 && minor == 0 && rotation == 0);
  assert(kind == LI_TOUCH_EVENT_DOWN || kind == LI_TOUCH_EVENT_MOVE || kind == LI_TOUCH_EVENT_UP);
  return record(kind == LI_TOUCH_EVENT_DOWN ? DOWN : kind == LI_TOUCH_EVENT_MOVE ? MOVE : UP, x, y);
}

static void check(unsigned index, int kind, float x, float y) {
  assert(index < count && events[index].kind == kind && events[index].x == x && events[index].y == y);
}

int main(void) {
  wiiu_direct_touch_reset();
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, false, 40, 50);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, false, false, 0, 0);
  assert(count == 0);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 100, 100);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 97, 104);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, false, 500, 300);
  assert(count == 2);
  check(0, POSITION, 100, 100);
  check(1, PRESS, 0, 0);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 96, 104);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 99, 99);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, false, false, 0, 0);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, false, false, 0, 0);
  assert(count == 5);
  check(2, POSITION, 96, 104);
  check(3, POSITION, 99, 99);
  check(4, RELEASE, 0, 0);

  count = 0;
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 200, 200);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, true, true, 201, 202);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 5, false, false, 0, 0);
  assert(count == 3);
  check(0, POSITION, 200, 200);
  check(1, PRESS, 0, 0);
  check(2, RELEASE, 0, 0);

  count = 0;
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 0, true, true, 200, 200);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 0, true, true, 201, 202);
  wiiu_direct_touch(MOUSE_MODE_ABSOLUTE, 0, false, false, 0, 0);
  assert(count == 4);
  check(2, POSITION, 201, 202);
  check(3, RELEASE, 0, 0);

  count = 0;
  wiiu_direct_touch(MOUSE_MODE_TOUCHSCREEN, 24, true, false, 640, 360);
  wiiu_direct_touch(MOUSE_MODE_TOUCHSCREEN, 24, true, true, 640, 360);
  wiiu_direct_touch(MOUSE_MODE_TOUCHSCREEN, 24, true, true, 641, 360);
  wiiu_direct_touch(MOUSE_MODE_TOUCHSCREEN, 24, true, false, 640, 360);
  wiiu_direct_touch(MOUSE_MODE_TOUCHSCREEN, 24, false, false, 0, 0);
  assert(count == 3);
  check(0, DOWN, 0.5f, 0.5f);
  check(1, MOVE, 641.0f / 1280, 0.5f);
  check(2, UP, 641.0f / 1280, 0.5f);
  puts("Pointer click stabilization and native touch release passed.");
}
