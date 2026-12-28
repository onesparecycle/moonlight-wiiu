// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "video_color.h"

// The editor uses the same draft as basic Settings. Never touch live input,
// storage, or a protocol merely because the user highlighted a row.
enum LabID {
    F_LATEST,F_AGE,F_BACKLOG,F_DRC,F_FPS,
    F_AX,F_CHANNELS,F_SAMPLES,F_QUEUE,F_LOCAL,
    F_ADAPT,F_POLL,F_PAD,F_RUMBLE,F_ROUTE,
    F_TOUCH,F_SLOP,F_SWAP,F_HUD,F_LOG,
    F_NET,F_PACKET,F_BUFFER,F_RATE,F_COLOR,
    F_AUTO,F_QUIT,F_BROWSE,F_SIZE,F_PROTOCOL,
    F_LEVELS,F_MATRIX,F_CHROMA,F_HOME_TV,F_FEEDBACK,F_COUNT
};
enum { LAB_ROWS=5, LAB_PAGES=(F_COUNT+LAB_ROWS-1)/LAB_ROWS };
static int lab,draft_disabled,draft_slop,draft_channels,draft_quit,draft_protocol;
static bool lab_confirm;
static const int ages[]={-1,0,8,12,16,20,25,33,40,50,67,100,150,200,250};
static const int backlog[]={0,34,40,50,60,67,80,100,125,150,200,250};
static const int buffers[]={0,128,256,512,768,1024,1280,1536,1792,2048,2304,2560,2816};
static const int slop[]={0,1,2,3,4,5,6,8,10,12,16,20,24};
static const int channels[]={AUDIO_CONFIGURATION_STEREO,AUDIO_CONFIGURATION_51_SURROUND,AUDIO_CONFIGURATION_71_SURROUND};
static const char *channel_names[]={"Stereo","5.1","7.1"};
static const char *transport[]={"LAN","WAN","Auto"};
static const char *pad_labels[]={"Enabled","Disabled"};
static const char *protocol_names[]={"Sunshine","Steam"};
static const int levels[]={VIDEO_LEVELS_AUTO,VIDEO_LEVELS_LIMITED,VIDEO_LEVELS_FULL,VIDEO_LEVELS_LEGACY};
static const char *level_names[]={"Auto","Limited","Full","Legacy"};
static const char *filter_names[]={"Point","Linear","Adaptive"};
static const char *matrix_names[]={"Auto","BT.601","BT.709"};
static const char *lab_groups[]={"Video timing","Audio","Controller","Touch and logs","Connection","Startup","Display color"};
_Static_assert(COUNT(lab_groups)==LAB_PAGES,"Feature lab pages");
typedef struct {
    const char *title,*key,*description;
    int *value;
    const int *steps;
    int n;
    const char *unit;
    const char **labels;
} LabField;
#define FIELD(name,key,desc,value,steps,unit,labels) {name,key,desc,&(value),steps,COUNT(steps),unit,labels}
#define FLAG(name,key,desc,value) FIELD(name,key,desc,value,binary,"",onoff)
static const LabField lab_fields[F_COUNT]={
    FLAG("Newest frame","latest_frame","Show the newest decoded frame. Older completed frames may be skipped.",draft.latest_frame),
    FIELD("Frame age","display_age_ms","Auto skips old frames after 20 or 40 ms only if a newer frame is ready.",draft.display_age_ms,ages,"ms",NULL),
    FIELD("Backlog recovery","backlog_ms","Ask for a keyframe after three late P frames. Recovery can cause a pause.",draft.backlog_ms,backlog,"ms",NULL),
    FLAG("GamePad only","gamepad_only","Skip TV video during play. The menu still uses both displays.",draft.gamepad_only),
    FIELD("Frame rate","fps","Use 60 for motion or try 30 to reduce decoder load.",draft.stream.fps,rates,"fps",NULL),
    FLAG("Native AX audio","audio_ax","Try native stereo at 48 kHz. SDL takes over if AX cannot start.",draft.audio_ax),
    FIELD("Channels","surround","Request the host layout. Stereo is the baseline for the GamePad.",draft_channels,tri,"",channel_names),
    FIELD("SDL period","audio_samples","Smaller buffers may respond faster. Raise this if audio breaks up.",draft.audio_samples,samples,"samples",NULL),
    FIELD("Queue cap","audio_queue_ms","Trim excess queued audio. Off removes the user cap. Watch for cuts.",draft.audio_queue_ms,queues,"ms",NULL),
    FLAG("Host speakers","localaudio","Ask Sunshine to play sound on the host as well as the Wii U.",draft_audio),
    FLAG("Adaptive polling","adaptive_poll","Poll at 4 ms while active, then return to the idle interval.",draft.adaptive_poll),
    FIELD("Poll interval","input_poll_ms","Shorter intervals use more CPU. The pad may repeat the same sample.",draft.input_poll_ms,polls,"ms",NULL),
    FIELD("GamePad input","disable_gamepad","Disable player one to make room for a fourth external controller.",draft_disabled,binary,"",pad_labels),
    FLAG("GamePad rumble","rumble","Try vibration for player one. Your game and host must send it.",draft.rumble),
    FIELD("Input route","viewonly / dsu / dsu_motion","Use Direct for PC games. DSU sends one pad to a trusted LAN emulator.",draft_route,routes,"",inputs),
    FIELD("Touch input","mouse_mode","Drag a touchpad, point at the display, or send native touch events.",draft_touch,tri,"",touch),
    FIELD("Pointer radius","pointer_slop","Keep a click steady until the stylus leaves this radius.",draft_slop,slop,"px",NULL),
    FLAG("Swap buttons","swap_buttons","Swap A with B and X with Y during play. Menus keep their mapping.",draft_swap),
    FIELD("Overlay","overlay","Show local frame and queue information. Detailed includes the test timer.",draft.overlay,tri,"",overlay),
    FIELD("SD logging","logs","Summary saves events. Per frame adds timing data and more SD writes.",draft.logs,tri,"",logs),
    FIELD("Network mode","remote","Auto lets the client choose. WAN limits the packet size to 1024 bytes.",draft.stream.streamingRemotely,tri,"",transport),
    FIELD("Packet size","packetsize","Use 1392 on Ethernet. Try 1024 only if larger packets cause problems.",draft.stream.packetSize,packets,"bytes",NULL),
    FIELD("Receive buffer","video_buffer_kib","Request space for video packets. The system may grant less.",draft.video_buffer_kib,buffers,"KiB",NULL),
    FIELD("Video bitrate","bitrate","Higher rates can preserve detail but add pressure on the network.",draft.stream.bitrate,bitrate,"kbps",NULL),
    FIELD("Video range","color_range","Ask Sunshine for full or limited levels. See Display color for Wii U settings.",draft.stream.colorRange,binary,"",ranges),
    FLAG("Auto-start","autostream","Start the selected app after the host check. Hold B at boot to bypass.",draft_auto),
    FLAG("End game on exit","quitappafter","Warning! A local exit can close the remote game and lose unsaved play.",draft_quit),
    FLAG("Find PCs at start","auto_discover","Browse on first launch without a saved host. X still refreshes manually.",draft.auto_discover),
    FIELD("Resolution","width / height","854 x 480 fits the GamePad. Larger frames take longer to decode.",draft.stream.width,widths,"",NULL),
    FIELD("Host protocol","protocol","Steam needs its own pairing file. First change separates flat host settings.",draft_protocol,binary,"",protocol_names),
    FIELD("Display levels","video_levels","Match the video range on Wii U. Try this if blacks look gray or lose detail.",draft.video_levels,levels,"",level_names),
    FIELD("Color matrix","video_matrix","Choose how Wii U converts video colors. Try this if hues look wrong.",draft.video_matrix,tri,"",matrix_names),
    FIELD("Smooth chroma","chroma_filter","Experimental. Smooth color only. Hold L or R on Resume to compare.",draft.chroma_filter,tri,"",filter_names),
    FLAG("Check PC TV mode","home_check_tv","WarpU Home tests 720p60 or 1080p60 on the PC. No mode change.",draft.home_check_tv),
    FLAG("Home feedback","home_feedback","Share performance counters with the paired PC once a second.",draft.home_feedback)
};
#undef FIELD
#undef FLAG

typedef struct {
    const char *why,*fix;
    int *change;
    int next;
    bool blocked;
} LabNote;

static LabNote lab_note(int id)
{
    bool steam=draft_protocol==HOST_STEAM;
    bool wan=draft.stream.streamingRemotely==STREAM_CFG_REMOTE;
    bool relay=draft_route>=2;
#define EXPLAIN(s) return (LabNote){.why=s}
#define FIX(s,f,v,x) return (LabNote){s,f,&(v),x,false}
#define STOP(s,f,v,x) return (LabNote){s,f,&(v),x,true}
    if (id==F_FEEDBACK && steam) EXPLAIN("Requires WarpU Home. Steam ignores this setting.");
    if (id==F_FEEDBACK && !draft.logs && !draft.overlay)
        FIX("Enable logging or overlay to collect metrics.","Enable compact overlay",draft.overlay,1);
    if (id==F_HOME_TV && steam) EXPLAIN("Requires WarpU Home. Steam ignores this setting.");
    if (id==F_HOME_TV && draft.gamepad_only) EXPLAIN("GamePad only is on. The PC display test is skipped.");
    if ((id==F_LEVELS || id==F_MATRIX) && draft.video_levels==VIDEO_LEVELS_LEGACY)
        EXPLAIN("Legacy uses the old conversion and ignores Color matrix.");
    if ((id==F_LEVELS && draft.video_levels==VIDEO_LEVELS_AUTO) ||
        (id==F_MATRIX && draft.video_matrix==VIDEO_MATRIX_AUTO)) {
        if (steam)
            EXPLAIN("With both on Auto, Steam uses the old conversion if H.264 has no color data.");
        EXPLAIN("Auto uses H.264 color data first, then the settings requested from Sunshine.");
    }
    if (steam && (id==F_PACKET || id==F_LOCAL || id==F_COLOR || id==F_BUFFER || id==F_BACKLOG ||
                  id==F_QUIT || id==F_TOUCH || id==F_SLOP || id==F_CHANNELS))
        EXPLAIN("Sunshine only. Steam does not use this setting.");
    if (id==F_PROTOCOL && !draft.host_count) EXPLAIN("Add a computer first to choose its protocol.");
    if (id==F_PROTOCOL && steam) EXPLAIN("Needs a private IPv4 address and a Steam pairing file on SD.");
    if (id==F_NET && wan && steam)
        STOP("Steam supports local connections only.","Return to Auto",draft.stream.streamingRemotely,STREAM_CFG_AUTO);
    if (id==F_ROUTE && relay && draft_disabled)
        STOP("DSU requires the GamePad as player one.","Enable GamePad",draft_disabled,0);
    if (id==F_ROUTE && relay && wan)
        STOP("DSU is local only. Do not expose UDP 26760.","Use Direct",draft_route,0);
    if (id==F_ROUTE && relay)
        EXPLAIN("LAN only. Direct input is off. Select pad 0 on UDP 26760.");
    if (id==F_ROUTE && draft_route==1) EXPLAIN("View only blocks all remote input. Menu buttons still work.");
    if (id==F_AGE && draft.latest_frame)
        FIX("Newest frame leaves no older picture to expire.","Turn off Newest frame",draft.latest_frame,0);
    if (id==F_LATEST && draft.display_age_ms && draft.latest_frame)
        FIX("Frame age is ignored while Newest frame is on.","Clear frame age",draft.display_age_ms,0);
    if (id==F_AX && draft_channels && !steam)
        FIX("AX needs stereo. Surround falls back to SDL.","Request stereo",draft_channels,0);
    if (id==F_CHANNELS && draft.audio_ax && draft_channels)
        FIX("AX cannot play surround. SDL will be used.","Use SDL",draft.audio_ax,0);
    if (id==F_SAMPLES && draft.audio_ax && (!draft_channels || steam))
        FIX("The SDL period applies only if AX falls back.","Use SDL",draft.audio_ax,0);
    if (id==F_QUEUE && !draft.audio_ax && draft.audio_queue_ms &&
        draft.audio_queue_ms*48<draft.audio_samples*2)
        EXPLAIN("SDL raises this limit to at least two negotiated periods.");
    if (id==F_ADAPT && draft.input_poll_ms<=4)
        FIX("Already polling at 4 ms or faster. No extra speedup.","Set idle poll to 8 ms",draft.input_poll_ms,8);
    if (id==F_PACKET && wan && draft.stream.packetSize>1024)
        FIX("WAN caps this request at 1024 bytes.","Set 1024 bytes",draft.stream.packetSize,1024);
    if ((id==F_SWAP || id==F_RUMBLE || id==F_TOUCH || id==F_SLOP) && draft_route)
        EXPLAIN("Only Direct uses this control. Check Input route first.");
    if ((id==F_RUMBLE || id==F_TOUCH || id==F_SLOP) && draft_disabled)
        FIX("The GamePad is disabled for this profile.","Enable GamePad",draft_disabled,0);
    if (id==F_SLOP && draft_touch!=MOUSE_MODE_ABSOLUTE)
        FIX("Pointer radius only affects absolute pointing.","Use Pointer",draft_touch,MOUSE_MODE_ABSOLUTE);
    if ((id==F_HUD || id==F_LOG) && !draft.logs && !draft.overlay)
        FIX("Both off disables the timed test and the stream report.","Use Compact overlay",draft.overlay,1);
    if (id==F_AUTO && (draft.warnings || !draft.address))
        EXPLAIN("Auto-start needs a saved host with valid settings.");
    if (id==F_QUIT && draft_quit)
        FIX("Quick controls > Disconnect always leaves the game open.","Keep game open",draft_quit,0);
    if (id==F_LOG && draft.logs==2) EXPLAIN("Each session can add up to 32 MiB of frame data on SD.");
    if (id==F_NET && wan) EXPLAIN("Do not use DSU or Steam with a remote host.");
    return (LabNote){0};
#undef STOP
#undef EXPLAIN
#undef FIX
}

static void lab_begin(PCONFIGURATION c)
{
    lab=0;
    lab_confirm=false;
    draft_disabled=!!disable_gamepad;
    draft_slop=pointer_slop;
    draft_channels=c->stream.audioConfiguration==AUDIO_CONFIGURATION_71_SURROUND ? 2 :
        c->stream.audioConfiguration==AUDIO_CONFIGURATION_51_SURROUND ? 1 : 0;
    draft_quit=c->quitappafter;
    draft_protocol=config_host_protocol(c);
}

static int lab_blocker(void)
{
    for(int i=0;i<F_COUNT;i++) if (lab_note(i).blocked) return i;
    return -1;
}

static void lab_value(int id,char *out,size_t cap)
{
    const LabField *f=&lab_fields[id];
    int v=*f->value;
    if (id==F_SIZE) snprintf(out,cap,"%d x %d",v,draft.stream.height);
    else if (id==F_AGE && v==-1) snprintf(out,cap,"%s",tr("Auto"));
    else if (f->labels && v>=0 && v<f->n) snprintf(out,cap,"%s",tr(f->labels[v]));
    else if (!v && !f->labels) snprintf(out,cap,"%s",tr(id==F_BUFFER ? "Default" : "Off"));
    else snprintf(out,cap,"%d %s",v,tr(f->unit));
}

static UiRect lab_rect(int i) { return ui_rect(62,157+89*i,433,78); }
static UiRect lab_arrow(int side) { return ui_rect(side ? 1103 : 562,194,71,68); }

static void lab_draw(void)
{
    const LabField *f=&lab_fields[lab];
    LabNote note=lab_note(lab);
    int group=lab/LAB_ROWS,blocked=lab_blocker();
    header("Feature lab");
    label(64,55,24,370,TAG,"%d / %d    %s",group+1,LAB_PAGES,tr(lab_groups[group]));
    centered(881,55,23,350,blocked>=0 ? WARNING : TAG,blocked>=0 ? "Conflict" : "Editing a draft");
    label(79,132,22,406,MUTED,"%s",tr(draft.profiles.sectioned ? "Selected computer" : "Shared profile"));
    for(int i=0;i<LAB_ROWS;i++) {
        int id=group*LAB_ROWS+i;
        if (id>=F_COUNT) break;
        UiRect r=lab_rect(i);
        ui_face(r,21,id==lab ? UI_SELECTED : UI_NORMAL);
        char value[48]; lab_value(id,value,sizeof value);
        label(r.x+24,r.y+35,26,380,id==lab ? TAG : INK,"%s",tr(lab_fields[id].title));
        label(r.x+24,r.y+62,21,380,lab_note(id).blocked ? WARNING : MUTED,"%s%s",
            lab_note(id).blocked ? "!  " : "",value);
    }
    ui_face(ui_rect(517,116,701,480),26,UI_NORMAL);
    centered(547,168,24,640,MUTED,f->key);
    char value[48];lab_value(lab,value,sizeof value);
    for(int i=0;i<2;i++){
        UiRect arrow=lab_arrow(i);
        ui_face(arrow,22,UI_NORMAL);
        ui_chevron(arrow.x+35,arrow.y+34,i?1:-1,0,TAG);
    }
    centered(640,241,34,456,TAG,value);
    paragraph(556,311,24,620,INK,f->description);
    Font_Box(554,370,621,2,1,EDGE);
    label(556,413,25,617,note.why ? WARNING : TAG,"%s",
        tr(note.blocked ? "Resolve before applying" : note.why ? "Interaction" : "Ready"));
    paragraph(556,459,24,620,MUTED,note.why ? note.why : "Changes take effect on the next stream. B discards your edits.");
    if (note.fix)
        label(556,550,24,618,TAG,"%s    %s",lab_confirm ? tr("X  Confirm") : "Y",tr(note.fix));
    else if (blocked>=0)
        label(556,550,24,618,WARNING,"!    %s",tr(lab_fields[blocked].title));
    if (lab_confirm) {
        const struct key_hint keys[]={{"B","Back"},{"X","Confirm change"}};
        footer(keys,COUNT(keys));
    } else {
        struct key_hint keys[6]={{"B","Cancel"},{"L/R","Page"},{"X","Basic"},{"A","Apply"},{"+","Save"}};
        if(note.fix) keys[5]=(struct key_hint){"Y","Fix"};
        footer(keys,note.fix?6:5);
    }
}

static void lab_step(int direction)
{
    if (lab==F_PROTOCOL && !draft.host_count) return;
    const LabField *f=&lab_fields[lab];
    int i=direction>0 ? 0 : f->n-1;
    while (i>=0 && i<f->n && (direction>0 ? f->steps[i]<=*f->value : f->steps[i]>=*f->value))
        i+=direction;
    i=(i+f->n)%f->n;
    *f->value=f->steps[i];
    if (lab==F_SIZE) draft.stream.height=heights[i];
}

static void options_input(PCONFIGURATION c, uint32_t buttons);
static void lab_input(PCONFIGURATION c,uint32_t b)
{
    LabNote note=lab_note(lab);
    if (lab_confirm) {
        if (b&VPAD_BUTTON_B) lab_confirm=false;
        else if ((b&VPAD_BUTTON_X) && note.change) {
            *note.change=note.next;
            lab_confirm=false;
        }
    } else if (b&VPAD_BUTTON_B) page=HOME;
    else if (b&VPAD_BUTTON_X) page=OPTIONS;
    else if (b&VPAD_BUTTON_Y) lab_confirm=note.fix!=NULL;
    else if (b&VPAD_BUTTON_DOWN) lab=(lab+1)%F_COUNT;
    else if (b&VPAD_BUTTON_UP) lab=(lab+F_COUNT-1)%F_COUNT;
    else if (b&(VPAD_BUTTON_L|VPAD_BUTTON_R)) {
        int step=(b&VPAD_BUTTON_L) ? -1 : 1;
        int group=(lab/LAB_ROWS+LAB_PAGES+step)%LAB_PAGES;
        lab=group*LAB_ROWS+lab%LAB_ROWS;
        if (lab>=F_COUNT) lab=F_COUNT-1;
    }
    else if (b&VPAD_BUTTON_LEFT) lab_step(-1);
    else if (b&VPAD_BUTTON_RIGHT) lab_step(1);
    else if (b&(VPAD_BUTTON_PLUS|VPAD_BUTTON_A)) options_input(c,b);
}

static uint32_t lab_tap(int x,int y)
{
    if (lab_confirm) return 0;
    for(int i=0;i<LAB_ROWS;i++) if (ui_hit(lab_rect(i),x,y)) {
        int id=lab/LAB_ROWS*LAB_ROWS+i;
        if (id>=F_COUNT) return 0;
        lab=id;
        dirty=true;
    }
    if (ui_hit(lab_arrow(0),x,y)) return VPAD_BUTTON_LEFT;
    if (ui_hit(lab_arrow(1),x,y)) return VPAD_BUTTON_RIGHT;
    return 0;
}
