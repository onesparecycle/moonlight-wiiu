// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Included by menu.c. Selection and activation remain separate on touch.
static int rescue_row;
static bool rescue_confirm;
static const char *rescue_message;

void menu_open_recovery(void)
{
    rescue_row=0;
    rescue_message=NULL;
    rescue_confirm=false;
    page=RECOVERY;
    dirty=true;
}

static UiRect action_rect(int i) { return ui_rect(62,123+77*i,1156,66); }
static void action_line(int i,int current,const char *name,const char *value)
{
    UiRect r=action_rect(i);
    ui_face(r,19,i==current ? UI_SELECTED : UI_NORMAL);
    label(96,r.y+43,28,638,i==current ? TAG : INK,"%s",tr(name));
    centered(753,r.y+42,25,390,TAG,value);
    ui_chevron(1174,r.y+33,1,0,TAG);
}

static bool action_touch(int x,int y,int count,int *current)
{
    for (int i=0;i<count;i++) if (ui_hit(action_rect(i),x,y)) {
        *current=i;
        dirty=true;
        return true;
    }
    return false;
}

static void recovery_draw(PCONFIGURATION c)
{
    const char *names[]={"Load saved settings","Restore last known good","Load previous save",
                         "Remember as working","Replace saved settings"};
    const char *detail[]={"Reopen warpu.conf without auto-start. Your current changes will be discarded.",
        "Try the snapshot you marked as working. Nothing is written to the card.",
        "Try warpu.conf.bak in memory. Auto-start stays off until you enable it.",
        "Confirm a profile you tested. This replaces the previous working snapshot.",
        "Write the restored profile to warpu.conf. The previous file becomes the backup."};
    header("Recovery");
    centered(717,54,23,495,c->recovery ? WARNING : TAG,c->recovery ? "Temporary settings" : "Standard startup");
    for(int i=0;i<5;i++)
        action_line(i,rescue_row,names[i],i<3 ? "Preview" : i==3 ? "Checkpoint" : "Save to SD");
    paragraph(79,551,26,1117,rescue_confirm || rescue_message ? WARNING : MUTED,
              rescue_message ? rescue_message : detail[rescue_row]);
    const struct key_hint keys[]={{"B",rescue_confirm ? "Cancel" : "Home"},
        {"Up/Down","Select"},{rescue_confirm ? "X" : "A",rescue_confirm ? "Confirm" : "Choose"}};
    footer(keys,COUNT(keys));
}

static void recovery_input(PCONFIGURATION c,uint32_t b)
{
    if (b&VPAD_BUTTON_B) {
        if (!rescue_confirm) page=HOME;
        rescue_confirm=false;
        rescue_message=NULL;
        return;
    }
    if (b&(VPAD_BUTTON_UP|VPAD_BUTTON_DOWN)) {
        rescue_row=(rescue_row+(b&VPAD_BUTTON_DOWN ? 1 : 4))%5;
        rescue_confirm=false;
        rescue_message=NULL;
    } else if (!rescue_confirm && (b&VPAD_BUTTON_A)) {
        rescue_message=NULL;
        if (rescue_row==4 && !c->recovery) rescue_message="First load a saved profile into memory.";
        else if (rescue_row==3 && c->recovery) rescue_message="Save or restore the profile before marking it as working.";
        else if (rescue_row>=3 && (!c->address || c->warnings)) rescue_message="Select a computer and resolve any config warnings first.";
        else rescue_confirm=true;
    } else if (rescue_confirm && (b&VPAD_BUTTON_X)) {
        rescue_confirm=false;
        if (rescue_row<3) {
            if (!config_recall(c,(enum restore_source)rescue_row)) {
                rescue_message="Missing or invalid profile. Your current settings are unchanged.";
                return;
            }
            state=STATE_DISCONNECTED;
            unsaved=true;
            notice("Temporary profile. Auto-start off. Use Recovery to keep these settings.",false);
        } else {
            bool checkpoint=rescue_row==3;
            if (!(checkpoint ? config_mark_good(c) : config_commit_recovery(c))) {
                rescue_message="Cannot save. Check the SD lock and free space.";
                return;
            }
            if (!checkpoint) unsaved=false;
            notice(checkpoint ? "Working snapshot saved separately." : "Restored settings saved to the SD card.",false);
        }
        page=HOME;
    }
}
