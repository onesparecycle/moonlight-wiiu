// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifndef UI_TXT
#define UI_TXT(s) (s)
#endif
#include "pc_list.h"
#include "system_ui.h"
#include <stdio.h>
#include <string.h>

// The list, pointer hit tests and page buttons share the same row geometry.
enum { PC_PAGE = 4, SUNSHINE_HTTP_PORT = 47989 };

static inline UiRect pc_tile(int row)
{
    return ui_rect(62,157 + row * 111,1156,98);
}

static inline void pc_text(int x,int y,int size,int width,unsigned color,const char *s)
{
    char clipped[384];
    if (Font_TextWidth(size,s)>width) {
        size_t n=Font_Fit(size,width-Font_TextWidth(size,"..."),s);
        if (n>sizeof clipped-4) n=sizeof clipped-4;
        memcpy(clipped,s,n);
        memcpy(clipped+n,"...",4);
        s=clipped;
    }
    Font_Label(x,y,size,width,color,s);
}

static inline void pc_draw_row(int row,const PcRow *pc,bool selected,bool connected,bool paired)
{
    UiRect r=pc_tile(row);
    ui_face(r,21,selected ? UI_SELECTED : UI_NORMAL);
    int y=r.y;
    bool live=pc->ip[0]!=0;
    bool unsupported=live && pc->port!=SUNSHINE_HTTP_PORT;
    unsigned tint=unsupported ? UI_WARNING : connected || live ? UI_ACCENT : UI_MUTED;
    Font_Box(121,y+58,12,16,2,tint);
    Font_Box(104,y+70,46,5,2,tint);
    Font_Box(92,y+24,70,42,6,tint);
    ui_gradient(ui_rect(97,y+29,60,31),2,live ? 0x56BDEE : 0xB6C5CB,0xF5FAFC);
    Font_Box(145,y+53,12,12,6,UI_WHITE);
    Font_Box(147,y+55,8,8,4,live ? 0x0C996D : UI_EDGE);

    char detail[320];
    const char *name=pc->name[0] ? pc->name : pc->host;
    if (live && strcmp(pc->host,pc->ip))
        snprintf(detail,sizeof detail,"%s    /    %s",pc->ip,pc->host);
    else if (pc->name[0]) snprintf(detail,sizeof detail,"%s",pc->host);
    else snprintf(detail,sizeof detail,"%s",pc->steam ? "Steam Remote Play" : "Sunshine");
    pc_text(191,y+42,30,718,UI_INK,name);
    pc_text(191,y+76,23,718,UI_MUTED,detail);
    Font_Box(930,y+19,2,60,0,UI_EDGE);
    const char *status=unsupported ? "Custom port" : connected ? (paired ? "Paired" : "Connected") :
                       pc->steam ? "Steam" : pc->paired ? "Paired before" :
                       pc->slot>=0 ? "Saved" : "New";
    char port[32];
    snprintf(port,sizeof port,"Port %u",(unsigned)pc->port);
    ui_center(ui_rect(944,y+12,251,40),25,tint,UI_TXT(status));
    ui_center(ui_rect(944,y+49,251,32),21,UI_MUTED,
              unsupported ? port : UI_TXT(live ? "Nearby" : pc->steam ? "Experimental" : "Manual connect"));
}
