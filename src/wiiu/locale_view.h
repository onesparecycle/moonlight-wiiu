// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The editor previews both settings without saving a host or a stream draft.
static struct { int row; UiPrefs before; bool failed; } appearance;

static void appearance_open(void)
{
    appearance.row=0;
    appearance.before=ui_prefs;
    appearance.failed=false;
    page=APPEARANCE;
}

static UiRect appearance_row(int i) {return ui_rect(62,140+i*117,1156,98);}

static void appearance_draw(void)
{
    header("Language and contrast");
    const char *names[]={"Menu language","High contrast"};
    const char *values[]={ui_prefs.ru ? "Русский" : "English",ui_prefs.contrast ? "On" : "Off"};
    for (int i=0;i<2;++i) {
        UiRect r=appearance_row(i);
        ui_face(r,23,i==appearance.row ? UI_SELECTED : UI_NORMAL);
        label(115,r.y+60,32,570,i==appearance.row ? TAG : INK,"%s",tr(names[i]));
        ui_chevron(760,r.y+49,-1,0,TAG);
        centered(793,r.y+61,34,319,TAG,values[i]);
        ui_chevron(1152,r.y+49,1,0,TAG);
    }
    ui_face(ui_rect(62,380,1156,107),22,UI_NORMAL);
    label(114,445,31,1040,INK,"%s",tr("Preview   /   WarpU   854 x 480   60 FPS"));
    paragraph(79,543,26,1117,appearance.failed ? WARNING : MUTED,appearance.failed ?
        "Cannot save. Check the SD lock. Try A again or B to cancel." :
        "Tap a row or press Left or Right to preview. A saves. B cancels.");
    const struct key_hint keys[]={{"B","Cancel"},{"D-pad","Edit"},{"A","Save"}};
    footer(keys,COUNT(keys));
}

static uint32_t appearance_tap(int x,int y)
{
    for (int i=0;i<2;++i) if(ui_hit(appearance_row(i),x,y)) {
        appearance.row=i;
        return VPAD_BUTTON_RIGHT;
    }
    return 0;
}

static void appearance_input(uint32_t b)
{
    appearance.failed=false;
    if (b&VPAD_BUTTON_B) {
        ui_prefs=appearance.before;
        page=ABOUT;
    } else if (b&VPAD_BUTTON_A) {
        if (locale_store()) page=ABOUT;
        else appearance.failed=true;
    } else if (b&(VPAD_BUTTON_UP|VPAD_BUTTON_DOWN)) appearance.row^=1;
    else if (b&(VPAD_BUTTON_LEFT|VPAD_BUTTON_RIGHT)) {
        if (appearance.row) ui_prefs.contrast=!ui_prefs.contrast;
        else ui_prefs.ru=!ui_prefs.ru;
    }
}
