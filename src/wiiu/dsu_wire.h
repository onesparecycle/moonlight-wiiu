// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Host values only. No C structures are placed directly on the network.
typedef struct {
  uint16_t buttons; // DSU bit mask, Share at bit 0 and Square at bit 15
  bool home;
  uint8_t lx, ly, rx, ry; // 128 centered, positive Y up
  bool touching;
  uint8_t touch_id;
  uint16_t x, y;
  float accel[3]; // X, Y, Z in g
  float gyro[3];  // pitch, yaw, roll in degrees per second
} DsuSample;

enum DsuRequest { DSU_IGNORE, DSU_VERSION, DSU_PORT, DSU_SUBSCRIBE, DSU_MOTOR_PROBE };

// Pass the full datagram length. Receive buffers should hold more than 28 bytes.
enum DsuRequest dsu_parse(const uint8_t *packet, size_t len);

// A pad report needs a sample. Other requests ignore it. Motor probes are
// counted silently and produce no reply. Returns 0 on error or for a probe,
// or the exact datagram length. The caller manages subscriptions and timing.
size_t dsu_reply(uint8_t out[100], enum DsuRequest kind, const DsuSample *sample,
                 uint32_t seq, uint64_t us);
