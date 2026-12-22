// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Immediate-mode controls. No app, SDK, allocation or input state. A backend
// supplies the Font_* drawing primitives on a 1280 x 720 logical canvas.
#include "font.h"
#include <stdbool.h>

typedef struct { int x, y, w, h; } UiRect;
enum {
    UI_INK = 0x42494B, UI_MUTED = 0x586365, UI_ACCENT = 0x006C88,
    UI_EDGE = 0xBCC5C7, UI_FOCUS = 0x00AFAE, UI_WARNING = 0xA13F16,
    UI_WHITE = 0xFFFFFF, UI_PAPER = 0xF5F6F6
};
typedef enum { UI_NORMAL, UI_SELECTED, UI_DISABLED, UI_INSET } UiFace;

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

static inline void ui_fill(UiRect r, int radius, unsigned rgb)
{
    Font_Box(r.x,r.y,r.w,r.h,radius,rgb);
}

static inline unsigned ui_mix(unsigned a, unsigned b, unsigned t)
{
    // t in [0,256]. Interpolate red and blue in parallel.
    const unsigned rb = 0xff00ff, g = 0xff00;
    return ((((a&rb)*(256-t)+(b&rb)*t)>>8)&rb) |
           ((((a&g)*(256-t)+(b&g)*t)>>8)&g);
}

static inline void ui_gradient(UiRect r, int radius, unsigned a, unsigned b)
{
    if (r.w < 1 || r.h < 1) return;
    if (radius > r.w/2) radius = r.w/2;
    if (radius > r.h/2) radius = r.h/2;
    // Integer circle scan conversion. Each half walks the edge only once.
    int dx = 0;
    for (int j=0; j<(r.h+1)/2; ++j) {
        int pad = 0;
        if (j < radius) {
            int dy = 2*(radius-j)-1;
            while (dx < radius && (2*dx+1)*(2*dx+1)+dy*dy <= 4*radius*radius) ++dx;
            pad = radius-dx;
        }
        unsigned t = r.h == 1 ? 0 : (unsigned)j*256/(r.h-1);
        Font_Box(r.x+pad,r.y+j,r.w-2*pad,1,0,ui_mix(a,b,t));
        if (j != r.h-j-1)
            Font_Box(r.x+pad,r.y+r.h-j-1,r.w-2*pad,1,0,ui_mix(b,a,t));
    }
}

// Bounds describe the visible face and hit area. Reserve 4 pixels below
// raised controls for the shadow. Selected controls use a double aqua rim.
static inline void ui_face(UiRect r, int radius, UiFace style)
{
    if (style == UI_INSET || style == UI_DISABLED) {
        ui_fill(r,radius,0xC0C7CA);
        ui_gradient(ui_inset(r,2),radius-2,style == UI_INSET ? 0xE2E7E8 : 0xD5DBDC,
                    style == UI_INSET ? 0xFFFFFF : 0xE6EBEC);
        return;
    }
    const bool focus = style == UI_SELECTED;
    UiRect shadow = r;
    shadow.y += 4;
    ui_fill(shadow,radius,0xCDD1D2);
    shadow.y -= 2;
    ui_fill(shadow,radius,0xADB5B8);
    ui_fill(r,radius,focus ? 0x00A1B3 : 0xB4BCBE);
    if (focus) {
        ui_gradient(ui_inset(r,2),radius-2,0x60EFE0,0x11C5B1);
        ui_fill(ui_inset(r,5),radius-5,0x0C9999);
    }
    int rim = focus ? 7 : 2;
    ui_fill(ui_inset(r,rim),radius-rim,UI_WHITE);
    ui_gradient(ui_inset(r,rim+3),radius-rim-3,0xFFFFFF,focus ? 0xDDF7F6 : 0xE4E8E9);
}

static inline void ui_center(UiRect r, int size, unsigned color, const char *text)
{
    int spare = r.w-Font_TextWidth(size,text);
    int dx = spare > 0 ? spare/2 : 0;
    Font_Label(r.x+dx,r.y+r.h/2+size*35/100,size,r.w-dx,color,text);
}

static inline void ui_button(UiRect r, UiFace face, int size, const char *text)
{
    ui_face(r,r.h/3,face);
    ui_center(ui_inset(r,6),size,face == UI_SELECTED ? UI_ACCENT : UI_INK,text);
}

static inline void ui_action(UiRect r, UiFace face, int size, const char *key, const char *action)
{
    ui_face(r,r.h/2,face);
    int badge = Font_TextWidth(size,key)+15;
    if (badge < size+11) badge = size+11;
    int margin = (r.w-badge-9-Font_TextWidth(size,action))/2;
    if (margin < 6) margin = 6;
    UiRect k = ui_rect(r.x+margin,r.y+(r.h-size-11)/2,badge,size+11);
    ui_gradient(k,k.h/2,face==UI_SELECTED ? 0x099AB9 : 0x788589,
                face==UI_SELECTED ? 0x006582 : 0x465155);
    ui_center(k,size,UI_WHITE,key);
    int x = k.x+k.w+9;
    Font_Label(x,r.y+r.h/2+size*35/100,size,r.x+r.w-x-6,
               face==UI_SELECTED ? UI_ACCENT : UI_INK,action);
}

static inline void ui_chevron(int cx, int cy, int dx, int dy, unsigned color)
{
    for (int i=-11; i<=11; ++i) {
        int a = 5-(i<0 ? -i:i);
        Font_Box(cx-2+(dx ? a*dx:i),cy-2+(dy ? a*dy:i),5,5,2,color);
    }
}

// An original line icon for the Internet category.
static inline void ui_globe(int x, int y)
{
    const unsigned blue = 0x2995BC;
    Font_Box(x-28,y-28,56,56,28,blue);
    Font_Box(x-24,y-24,48,48,24,0xEDFAFF);
    for (int j=-23; j<=23; ++j) {
        int d = 13 - j*j*12/529;
        Font_Box(x-d-2,y+j,4,1,0,blue);
        Font_Box(x+d-2,y+j,4,1,0,blue);
    }
    Font_Box(x-24,y-11,48,4,0,blue);
    Font_Box(x-24,y+7,48,4,0,blue);
}

static inline void ui_screen(const char *title)
{
    Font_BeginCanvas();
    ui_gradient(ui_rect(0,0,1280,87),0,0x60C6EB,0xAEDEF5);
    Font_Box(0,87,1280,3,0,0x52B9DC);
    Font_Box(0,90,1280,4,0,UI_WHITE);
    ui_gradient(ui_rect(0,94,1280,520),0,0xE4E8EA,0xF5F6F6);
    ui_gradient(ui_rect(0,94,1280,12),0,0xCAD3D7,0xE4E8EA);
    Font_Box(0,614,1280,2,0,0xB9C1C3);
    Font_Box(0,616,1280,3,0,UI_WHITE);
    ui_gradient(ui_rect(0,619,1280,101),0,0xE0E5E7,0xF2F4F4);
    int w = Font_TextWidth(41,title);
    if (w > 1040) w = 1040;
    int x = (1280-w-80)/2;
    ui_globe(x+29,45);
    Font_Label(x+75,60,41,w,0x265469,title);
}
