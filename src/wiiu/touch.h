#pragma once

#include <stdint.h>
#include "../config.h"

#define TOUCH_WIDTH 1280
#define TOUCH_HEIGHT 720

void wiiu_direct_touch_reset(void);
void wiiu_direct_touch(mouse_modes mode, int slop, bool contact, bool valid,
                       uint16_t x, uint16_t y);
