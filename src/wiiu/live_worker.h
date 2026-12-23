// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Main-thread lifecycle. Start after a successful live_open. Stop and join
// before closing, reopening or modifying transport state.
bool live_worker_start(uint32_t opened_ms);
void live_worker_stop(void);

// Publish a redacted pre-action snapshot and handle at most one command.
// Only this caller runs action. Its result is acknowledged by the worker.
// Pressure prevents optional push traffic without suppressing status polls.
void live_worker_step(uint32_t now_ms, const char *snapshot,
                      bool (*action)(const char *name), bool pressure);
