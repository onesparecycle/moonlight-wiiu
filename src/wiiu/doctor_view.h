// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../storage.h"
#include <fcntl.h>
#include <unistd.h>

static int doctor_row, doctor_sd;

// Only an explicit X performs this small round trip. O_EXCL protects any
// pre-existing file, even one left behind by a power failure.
static bool doctor_write_check(void)
{
    const char path[]=WARPU_PATH "/.warpu-write-test";
    int fd=open(path,O_RDWR|O_CREAT|O_EXCL,0600);
    if (fd<0) return false;
    char data[4];
    bool ok=write(fd,"WARP",4)==4 && lseek(fd,0,SEEK_SET)==0 &&
            read(fd,data,4)==4 && !memcmp(data,"WARP",4);
    if (close(fd)) ok=false;
    return remove(path)==0 && ok;
}

static void doctor_input(uint32_t b)
{
    if (b&VPAD_BUTTON_B) page=HELP;
    else if (b&VPAD_BUTTON_X) {
        check_link();
        doctor_sd=doctor_write_check() ? 1 : -1;
    } else if (b&VPAD_BUTTON_DOWN) doctor_row=(doctor_row+1)%5;
    else if (b&VPAD_BUTTON_UP) doctor_row=(doctor_row+4)%5;
    else if (b&VPAD_BUTTON_A) {
        const enum HelpTopic target[]={H_SD,H_NET,H_HOST,H_VIDEO,H_TEST};
        help.topic=target[doctor_row];
        page=HELP;
    }
}

static void doctor_draw(PCONFIGURATION c,PSERVER_DATA s)
{
    const TrialResult *r=metrics_last_trial();
    bool online=state==STATE_CONNECTED;
    bool direct=!c->dsu && !c->viewonly && !disable_gamepad;
    const char *video=!r ? "No session data" : r->video_draws ?
        (r->audio_blocks ? "Video and audio" : "Video only") :
        (r->audio_blocks ? "Audio only" : "No media observed");
    header("WarpU Doctor");
    action_line(0,doctor_row,c->warnings ? "SD card / config warnings" : "SD card / settings",
        doctor_sd>0 ? "Read and write OK" : doctor_sd<0 ? "Check card" : "X to test");
    action_line(1,doctor_row,"Local network",help.link==LINK_OK ? "Socket and IP OK" :
        help.link==LINK_NO_SOCKET ? "Socket failed" : help.link==LINK_NO_IP ? "No IPv4" : "Link-local only");
    action_line(2,doctor_row,"Sunshine / last status", !online ? "Not connected" :
        s->paired ? "Paired" : "Needs pairing");
    action_line(3,doctor_row,"Last stream / client",video);
    action_line(4,doctor_row,"GamePad route",disable_gamepad ? "GamePad disabled" :
        c->viewonly ? "View only" : c->dsu ? "DSU" : "Direct");
    const char *hint[]={
        doctor_sd<0 ? "Check free space and the SD lock. An old test file also prevents a new check." :
        "Press X to create, read and remove a small test file and repeat the local network check.",
        "A local socket does not prove that the PC is reachable. Try Find PC or enter the host IP.",
        "Connect from Home. Press A again to pair. Check the PIN on your computer.",
        "Draws and decoded audio blocks are counted locally. Enable Summary logs before the next test.",
        direct ? "Stream Desktop. On the host, focus Setup > Doctor. Follow its button and stick test." :
                 "For normal games choose Direct and enable the GamePad. For Lichii check DSU in Help."
    };
    paragraph(79,551,25,1117,MUTED,hint[doctor_row]);
    const struct key_hint keys[]={{"B","Back"},{"Up/Down","Select"},{"X","Run checks"},{"A","Help"}};
    footer(keys,COUNT(keys));
}
