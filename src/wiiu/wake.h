// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
typedef enum { WAKE_SENT, WAKE_UNKNOWN, WAKE_SEND_FAILED } WakeResult;
// Call on the UI thread after a successful status response; exact address key.
bool wake_remember(const char *address, const char *mac);
// Sends one IPv4 limited-broadcast magic packet; called only on user action.
WakeResult wake_send(const char *address);
