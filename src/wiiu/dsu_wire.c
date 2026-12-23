// SPDX-License-Identifier: GPL-3.0-or-later
// Cemuhook DSU v1001, one virtual motion-capable pad. Wire layout reference:
// https://github.com/v1993/cemuhook-protocol/blob/82bf8a8/README.md
#include "dsu_wire.h"
#include <float.h>
#include <string.h>

_Static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 &&
               FLT_MAX_EXP == 128, "DSU motion requires binary32");

enum { VERSION = 1001, MSG_VERSION = 0x100000, MSG_PORT, MSG_PAD, MSG_MOTOR_INFO = 0x110001 };
static const uint8_t pad_mac[6] = {0x02, 0x57, 0x49, 0x49, 0x55, 0x01};

static uint16_t get16(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
  return get16(p) | ((uint32_t)get16(p + 2) << 16);
}

static void put16(uint8_t *p, uint16_t v)
{
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
  put16(p, (uint16_t)v);
  put16(p + 2, (uint16_t)(v >> 16));
}

static void put_float(uint8_t *p, float v)
{
  uint32_t bits;
  memcpy(&bits, &v, sizeof(bits));
  put32(p, bits);
}

// IEEE CRC-32, treating the checksum field as zero. The nibble table keeps
// the encoder stateless and small, including on the big-endian Wii U.
static uint32_t checksum(const uint8_t *p, size_t n)
{
  static const uint32_t step[16] = {
    0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
    0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
    0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c
  };
  uint32_t crc = UINT32_MAX;
  for (size_t i = 0; i < n; ++i) {
    if (i < 8 || i >= 12) crc ^= p[i];
    crc = step[crc & 15] ^ (crc >> 4);
    crc = step[crc & 15] ^ (crc >> 4);
  }
  return ~crc;
}

enum DsuRequest dsu_parse(const uint8_t *packet, size_t len)
{
  if (!packet || len < 20 || len > 28 || memcmp(packet, "DSUC", 4) ||
      get16(packet + 4) != VERSION || get16(packet + 6) != len - 16 ||
      get32(packet + 8) != checksum(packet, len)) return DSU_IGNORE;

  switch (get32(packet + 16)) {
    case MSG_VERSION:
      return len == 20 ? DSU_VERSION : DSU_IGNORE;
    case MSG_PORT: {
      if (len < 25 || get32(packet + 20) != len - 24) return DSU_IGNORE;
      bool found = false;
      for (size_t i = 24; i < len; ++i) {
        if (packet[i] > 3) return DSU_IGNORE;
        if (!packet[i]) found = true;
      }
      return found ? DSU_PORT : DSU_IGNORE;
    }
    case MSG_MOTOR_INFO:
      // The optional extension probes every slot even on a single-pad server.
      // Check selector syntax only. We advertise no capability and never take
      // an action on a motor packet, including the separate 0x110002 command.
      if (len != 28 || (packet[20] & ~3u)) return DSU_IGNORE;
      if ((packet[20] & 1) && packet[21] > 3) return DSU_IGNORE;
      return DSU_MOTOR_PROBE;
    case MSG_PAD:
      // No filters means all pads. If both are supplied, both must match.
      if (len != 28 || (packet[20] & ~3u)) return DSU_IGNORE;
      if ((packet[20] & 1) && packet[21] != 0) return DSU_IGNORE;
      if ((packet[20] & 2) && memcmp(packet + 22, pad_mac, 6)) return DSU_IGNORE;
      return DSU_SUBSCRIBE;
    default:
      return DSU_IGNORE;
  }
}

size_t dsu_reply(uint8_t out[100], enum DsuRequest kind, const DsuSample *sample,
                 uint32_t seq, uint64_t us)
{
  if (!out) return 0;
  size_t len;
  uint32_t type;
  switch (kind) {
    case DSU_VERSION:   len = 22; type = MSG_VERSION; break;
    case DSU_PORT:      len = 32; type = MSG_PORT; break;
    case DSU_SUBSCRIBE:
      if (!sample) return 0;
      len = 100; type = MSG_PAD; break;
    default: return 0;
  }
  memset(out, 0, len);
  memcpy(out, "DSUS", 4);
  put16(out + 4, VERSION);
  put16(out + 6, (uint16_t)(len - 16));
  put32(out + 12, 0x55494957u); // Stable synthetic server ID, independent of hardware.
  put32(out + 16, type);
  if (kind == DSU_VERSION) {
    put16(out + 20, VERSION);
  } else {
    out[21] = 2; // pad 0 connected
    out[22] = 2; // motion capable
    out[23] = 2; // virtual wireless controller, battery unknown
    memcpy(out + 24, pad_mac, 6);
  }
  if (kind == DSU_SUBSCRIBE) {
    out[31] = 1;
    put32(out + 32, seq);
    put16(out + 36, sample->buttons);
    out[38] = sample->home;
    out[40] = sample->lx;
    out[41] = sample->ly;
    out[42] = sample->rx;
    out[43] = sample->ry;
    // Left/down/right/up, Y/B/A/X, R/L/ZR/ZL in GamePad terminology.
    static const uint8_t bit[12] = {7, 6, 5, 4, 15, 14, 13, 12, 11, 10, 9, 8};
    for (unsigned i = 0; i < 12; ++i)
      out[44 + i] = (sample->buttons & (1u << bit[i])) ? 255 : 0;
    // The GamePad has one contact and no physical touchpad click.
    if (sample->touching) {
      out[56] = 1;
      out[57] = sample->touch_id;
      put16(out + 58, sample->x);
      put16(out + 60, sample->y);
    }
    put32(out + 68, (uint32_t)us);
    put32(out + 72, (uint32_t)(us >> 32));
    for (unsigned i = 0; i < 3; ++i) {
      put_float(out + 76 + i * 4, sample->accel[i]);
      put_float(out + 88 + i * 4, sample->gyro[i]);
    }
  }
  put32(out + 8, checksum(out, len));
  return len;
}
