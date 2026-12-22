// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>

typedef struct { int x, y, w, h; } UiRect;
static inline UiRect ui_rect(int x, int y, int w, int h)
{
    return (UiRect){x,y,w,h};
}

static inline bool ui_hit(UiRect r, int x, int y)
{
    return x >= r.x && x < r.x+r.w && y >= r.y && y < r.y+r.h;
}

static inline UiRect ui_inset(UiRect r, int n)
{
    return ui_rect(r.x+n,r.y+n,r.w-2*n,r.h-2*n);
}
