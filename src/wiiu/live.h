// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define LIVE_PORT 48963
#define LIVE_SESSION_MS 600000u

// One owner, the menu thread. Close before leaving the local debug context.
// Code is for local display only. Never include it in a snapshot or a log.
// Local selection only. 0 inspect, 1 draft navigation, 2 Full WarpU test.
bool live_open(const uint8_t ip[4], const uint8_t mask[4], int mode, uint32_t now_ms);
void live_close(void);
bool live_active(void);
bool live_control(void);
bool live_qa(void);
const char *live_code(void);
// Caller supplies a pre-action, redacted JSON object of at most 650 bytes.
// Only the menu can approve an eligible action, once per authenticated request.
void live_tick(uint32_t now_ms, const char *snapshot, bool (*action)(const char *name));
