// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_editor.h"
#include "ip_layout.h"
#include "system_ui.h"

static void ip_draw_column(const IpWheel *w, int i)
{
    UiRect r = ip_column(i);
    bool focus = i == w->cursor;
    ui_face(r,29,focus ? UI_SELECTED : UI_NORMAL);
    ui_gradient(ui_rect(r.x+12,r.y+12,r.w-24,77),17,0xCCD6D8,0xF5F7F7);
    ui_gradient(ui_rect(r.x+12,r.y+r.h-89,r.w-24,77),17,0xF5F7F7,0xCCD6D8);
    int middle = r.y+r.h/2;
    UiRect selection = ui_rect(r.x+11,middle-52,r.w-22,104);
    ui_gradient(selection,9,focus ? 0xD5F9F9 : 0xFFFFFF,focus ? 0xBAF1F4 : 0xF4F7F8);
    unsigned line = focus ? UI_FOCUS : UI_EDGE;
    Font_Box(r.x+13,middle-52,r.w-26,2,0,line);
    Font_Box(r.x+13,middle+52,r.w-26,2,0,line);
    // Keep the current number legible when moving through a boundary.
    // The value nearest the center is exactly what pressing A accepts.
    int offset = focus ? (int)(w->offset*84) : 0;
    for (int j=-1; j<=1; ++j) {
        int d = offset - j*84;
        int distance = d < 0 ? -d : d;
        if (distance > 104) continue;
        int size = 76 - distance/2;
        char value[4];
        snprintf(value,sizeof value,"%u",(unsigned)(uint8_t)(w->octet[i]+j));
        unsigned ink = focus ? UI_ACCENT : UI_INK;
        ui_center(ui_rect(r.x+30,middle+d-40,r.w-60,80),size,
                  j ? ui_mix(ink,0x829092,distance*2) : ink,value);
    }
    for (int sign=-1;sign<=1;sign+=2) {
        ui_chevron(r.x+36,middle+sign*86,0,sign,focus ? UI_ACCENT : UI_MUTED);
        ui_chevron(r.x+r.w-36,middle+sign*86,0,sign,focus ? UI_ACCENT : UI_MUTED);
    }
    if (i<3) Font_Box(r.x+r.w+9,middle+16,14,14,7,UI_MUTED);
}

static void ip_draw_wheels(const IpEditor *e, IpTranslate lookup)
{
    ui_screen(lookup("IP Address"));
    const uint8_t *ip=e->wheel.octet;
    IpKind kind=ip_classify(&e->net,ip);
    bool valid = kind == IP_PRIVATE || kind == IP_LINK_LOCAL || kind == IP_CGNAT || kind == IP_PUBLIC;
    const char *type = kind==IP_PRIVATE && ip_same_subnet(&e->net,ip) ? "Local network" : ip_label(kind);
    char address[16], message[120];
    ip_format(ip,address);
    bool draft=e->selected>=0 ? e->hints[e->selected].octets<4 : e->prefilled && !e->edited;
    const char *help = !valid ? "  •  Choose a host address" : draft ? "  •  Check the suggested numbers" : "";
    snprintf(message,sizeof message,"%s     %s%s",address,lookup(type),lookup(help));
    ui_center(ui_rect(48,102,1184,53),29,valid ? UI_INK : UI_WARNING,message);
    for (int i=0; i<4; ++i) ip_draw_column(&e->wheel,i);
    if (!e->count) {
        ui_center(ui_rect(60,445,1160,76),27,UI_MUTED,
                  lookup("Use the keypad for exact numbers or enter a host name with X."));
    }
    for (int i=0; i<(int)e->count; ++i) {
        UiRect r=ip_choice(i);
        ui_face(r,22,i==e->selected ? UI_SELECTED : UI_NORMAL);
        ip_hint_format(&e->hints[i],address);
        ui_center(ui_rect(r.x+6,r.y+9,r.w-12,31),23,UI_MUTED,lookup(e->hints[i].label));
        ui_center(ui_rect(r.x+6,r.y+39,r.w-12,38),27,UI_ACCENT,address);
    }
    ui_center(ui_rect(56,538,1168,68),25,UI_MUTED,
              lookup("Drag a number or tilt the stick.   L / R change by 10.   Hold ZL / ZR to speed up."));
    ui_action(ip_action_rect(IP_BACK),UI_NORMAL,26,"B",lookup("Back"));
    ui_action(ip_action_rect(IP_NAME),UI_NORMAL,25,"X",lookup("Host name"));
    ui_action(ip_action_rect(IP_PAD),UI_NORMAL,25,"+",lookup("Keypad"));
    if (e->count) ui_action(ip_action_rect(IP_HINT),UI_NORMAL,25,"Y",lookup("Suggest"));
    ui_action(ip_action_rect(IP_APPLY),valid ? UI_SELECTED : UI_DISABLED,27,"A",
              !valid ? lookup("Unavailable") : (kind==IP_PUBLIC || kind==IP_CGNAT) ? lookup("Review") : lookup("Connect"));
}

static void ip_draw_digits(const IpEditor *e, IpTranslate lookup)
{
    ui_screen(lookup("Number Keypad"));
    char text[64];
    snprintf(text,sizeof text,"%s %d %s",lookup("Number"),e->pad_index+1,lookup("of 4"));
    ui_center(ui_rect(62,157,532,62),32,UI_INK,text);
    ui_face(ui_rect(98,237,460,121),24,UI_INSET);
    snprintf(text,sizeof text,"%d",e->number);
    ui_center(ui_rect(98,237,460,121),73,UI_ACCENT,e->digits ? text : "–");
    for (int i=0; i<4; ++i) {
        bool active = i==e->pad_index;
        snprintf(text,sizeof text,"%d",active && e->digits ? e->number : e->pad[i]);
        ui_button(ip_part_rect(i),active ? UI_SELECTED : UI_NORMAL,32,text);
        if (i<3) Font_Box(ip_part_rect(i).x+120,421,7,7,3,UI_MUTED);
    }
    ui_center(ui_rect(62,456,532,52),25,e->invalid ? UI_WARNING : UI_MUTED,
              e->invalid ? lookup("Enter a value from 0 to 255.") : lookup("Choose a digit with A or tap it."));
    ui_center(ui_rect(62,506,532,52),25,UI_MUTED,lookup("Press + to set it or B to cancel."));
    const char *keys[] = {"1","2","3","4","5","6","7","8","9","Delete","0","OK"};
    for (int i=0; i<12; ++i)
        ui_button(ip_digit_rect(i),i==e->key ? UI_SELECTED : UI_NORMAL,i==9 ? 31 : 42,i==9 ? lookup(keys[i]) : keys[i]);
    ui_action(ip_action_rect(IP_BACK),UI_NORMAL,26,"B",lookup("Back"));
    ui_action(ip_action_rect(IP_NAME),UI_NORMAL,25,"L",lookup("Previous"));
    ui_action(ip_action_rect(IP_PAD),UI_NORMAL,25,"Y",lookup("Delete"));
    ui_action(ip_action_rect(IP_HINT),UI_NORMAL,25,"R",lookup("Next"));
    ui_action(ip_action_rect(IP_APPLY),UI_SELECTED,27,"+",lookup("Done"));
}

static void ip_draw_review(const IpEditor *e, IpTranslate lookup)
{
    ui_screen(lookup("Check IP Address"));
    char address[16];
    ip_format(e->wheel.octet,address);
    ui_face(ui_rect(123,162,1034,367),36,UI_NORMAL);
    ui_center(ui_rect(140,193,1000,63),32,UI_INK,
              ip_classify(&e->net,e->wheel.octet)==IP_PUBLIC ? lookup("Connect to this public address?") :
              lookup("Connect to this shared address?"));
    ui_center(ui_rect(158,263,964,113),63,UI_ACCENT,address);
    ui_center(ui_rect(140,390,1000,48),28,UI_MUTED,lookup("Only continue if you recognize this host."));
    ui_center(ui_rect(140,446,1000,46),26,UI_MUTED,lookup("No connection has been made yet."));
    ui_action(ip_action_rect(IP_BACK),UI_NORMAL,26,"B",lookup("Back"));
    ui_action(ip_action_rect(IP_APPLY),UI_SELECTED,27,"A",lookup("Connect"));
}

static const char *ip_original_text(const char *text) { return text; }

void ip_editor_draw(const IpEditor *e)
{
    ip_editor_draw_localized(e,NULL);
}

void ip_editor_draw_localized(const IpEditor *e, IpTranslate lookup)
{
    if (!lookup) lookup=ip_original_text;
    switch (e->mode) {
        case IP_ROLL: ip_draw_wheels(e,lookup); break;
        case IP_DIGITS: ip_draw_digits(e,lookup); break;
        case IP_CONFIRM: ip_draw_review(e,lookup); break;
    }
    Font_EndCanvas();
}
