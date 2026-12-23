// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pc_view.h"
#include "artwork.h"

// Both finger hit testing and rendering use these rectangles.
static inline UiRect switch_home_button(void) { return ui_rect(632,279,248,65); }
static inline UiRect switch_tile(int slot) {
    return ui_rect(62+(slot%3)*390,168+(slot/3)*163,374,146);
}

static inline void switch_draw_tile(int slot, const char *name, int id,
                                    bool focus, bool running)
{
    UiRect r=switch_tile(slot);
    ui_face(r,24,focus ? UI_SELECTED : UI_NORMAL);
    int x=r.x+20, y=r.y+31;
    const uint8_t *art=artwork_get(slot);
    if (art) Font_Image(x,y,84,84,art);
    else {
        static const unsigned tint[]={0x167F94,0x5961AD,0x147D62,0xAB4763,0x996028,0x3972AF};
        unsigned shade=tint[id%6];
        ui_gradient(ui_rect(x,y,84,84),16,ui_mix(shade,UI_WHITE,42),shade);
        char initial[5]={0};
        size_t n=1;
        while (n<4 && (name[n]&0xc0)==0x80) ++n;
        memcpy(initial,name,n);
        ui_center(ui_rect(x+6,y+4,72,76),40,UI_WHITE,initial);
    }
    pc_text(r.x+120,r.y+62,26,232,focus ? UI_ACCENT : UI_INK,name);
    if (running) {
        Font_Box(r.x+122,r.y+91,14,14,7,0x18896F);
        Font_Label(r.x+146,r.y+106,23,200,UI_ACCENT,UI_TXT("Running"));
    } else {
        char number[35];
        snprintf(number,sizeof number,"ID  %d",id);
        Font_Label(r.x+120,r.y+105,21,234,UI_MUTED,number);
    }
}

static inline void switch_steps(const char *endpoint)
{
    ui_face(ui_rect(63,164,1154,324),27,UI_NORMAL);
    const char *steps[]={"Add a game to Sunshine", "Connect Lichii to this Wii U", "Start from the Switch library"};
    const char *notes[]={"Use a name like Switch - Ocean Drive for each Sunshine app.",
                         "Choose pad 0, Handheld mode and touch bounds 0-853 by 0-479.",
                         "Press X to refresh. Select a game and press A to play with DSU."};
    for (int i=0;i<3;i++) {
        int y=184+i*98;
        Font_Box(98,y+12,55,55,27,UI_ACCENT);
        char number[2]={(char)('1'+i),0};
        ui_center(ui_rect(98,y+12,55,55),28,UI_WHITE,number);
        Font_Label(180,y+32,29,970,UI_INK,UI_TXT(steps[i]));
        Font_Label(180,y+71,24,990,UI_MUTED,UI_TXT(notes[i]));
    }
    pc_text(650,314,26,506,UI_ACCENT,endpoint);
}
