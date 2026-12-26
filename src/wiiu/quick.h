#pragma once

#include <stdbool.h>
#include <stdint.h>

enum quick_request { QUICK_CONTINUE, QUICK_DISCONNECT, QUICK_QUIT };

// Optional UI label lookup. Install on the menu thread before streaming.
// NULL restores the built-in English labels. No SD access on the renderer.
void quick_set_lookup(const char *(*lookup)(const char *));

// Reset between streams, before starting the input worker.
void quick_reset(bool steam, bool overlay_enabled);

// Call on the input worker for each fresh sample. A true result consumes it.
// During gaps, use quick_blocked() to decide whether to suppress held input.
bool quick_input(uint32_t hold, uint32_t trigger);
bool quick_blocked(void);

// Both displays use the same snapshot, including the preview and overlays.
// When panel is true, the shared font texture is ready to draw.
struct quick_frame { bool panel, hud, legacy; int lab; int chroma; /* -1 point, 0 configured, +1 adaptive */ };
struct quick_frame quick_prepare_frame(void);

// Individual queries for panel-only clients and tests.
void quick_physical(bool down);
bool quick_pulse(uint64_t ms, bool neutral);
bool quick_lab(const char *action);
bool quick_prepare(void);
bool quick_legacy_preview(void);

int quick_volume(void);
bool quick_hud_visible(void);
int quick_stop(void);
