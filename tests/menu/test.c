// Compile both production translation units intact for white-box assertions.
#define _GNU_SOURCE
#define WARPU_LIVE_TEST
#include "host.h"
#include <sys/stat.h>
#include "font.c"
#include "menu_touch.c"
#include "layout.h"
#define Font_BeginCanvas start_frame
#define Font_Label check_label
#define Font_EndCanvas finish_frame
#include "menu.h"
#include "wake.h"
static int wake_calls;
static WakeResult wake_fixture;
WakeResult wake_send(const char *address) { assert(address && *address); ++wake_calls; return wake_fixture; }
static bool fail_alloc;
static bool select_host(PCONFIGURATION conf, int index) {
    return !fail_alloc && config_select_host(conf,index);
}
#define config_select_host select_host
static char *duplicate(const char *text) { return fail_alloc ? NULL : strdup(text); }
#define strdup duplicate
#include "ip_platform.h"
static IpPlatformInput snapshot={.fresh=true};
static IpNetwork mock_net;
static int mock_hbl;
int wiiu_proc_uses_hbl_return(void) { return mock_hbl; }
IpPlatformInput ip_platform_input(void) { return snapshot; }
bool ip_platform_local(IpNetwork *net) { *net=mock_net; return net->local[0]!=0; }
#include "ip_view.c"
#include "decoder_lab.h"
DecoderLab bench;
const DecoderCase bench_cases[]={{"360p30-c1s1r1",640,360,30,0,0}};
void bench_start(unsigned depth) {
    bench=(DecoderLab){.running=true,.mode="decode",.count=depth ? 52 : 44,.pass=1,.passes=depth==BENCH_REPEAT ? 3u : 1u,.files={1}};
}
void bench_stop(void) { bench.running=false; }
void bench_tick(void) {}
#include "menu.c"
#include "quick.c"
#undef strdup
#undef config_select_host
#undef Font_BeginCanvas
#undef Font_Label
#undef Font_EndCanvas

_Atomic int state;
int is_error, autostream, swap_buttons, disable_gamepad;
mouse_modes mouse_mode;
char message_buffer[1024];
static uint32_t buttons;
static CONFIGURATION c;
static SERVER_DATA s;
static bool previews;
static TrialResult mock_trial;
static int progress=TRIAL_OFF;
static enum wiiu_link mock_link;
static int link_checks;
enum wiiu_link wiiu_link_check(void) { ++link_checks; return mock_link; }
static bool have_report;
const TrialResult *metrics_last_trial(void) {return have_report ? &mock_trial : NULL;}
int metrics_trial_progress(void) {return progress;}
void metrics_restart_trial(void) {progress=TRIAL_WAITING;}
static enum DsuStatus lease;
uint32_t wiiu_input_buttons_triggered(void) { return buttons; }
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION conf) { memset(conf,0,sizeof *conf); }
static enum { NORMAL, EMPTY, OFFLINE, MANY, UNTITLED, BLANK, NEWLINE, LONG_TITLE, GAMES } fixture;
int gs_applist(GS_CLIENT hnd, const SERVER_DATA *server, PAPP_LIST *list) {
    if (fixture==GAMES) {
        const char *names[]={"Desktop","Switch - Ocean Drive","Switch - Stardust","Switch - Moss Trail",
            "Switch - Café Racer","Switch - The Observatory","Switch - Paper Planes",
            "Switch - Night Train","Switch - ","Switch -  ","Switch - New\nline","xSwitch - Nope","Switch - Bad ID"};
        for (int i=COUNT(names)-1;i>=0;i--) {
            PAPP_LIST n=calloc(1,sizeof *n);
            n->next=*list; *list=n;
            n->name=strdup(names[i]); n->id=i==COUNT(names)-1 ? 0 : 700+i;
        }
        return GS_OK;
    }
    if (fixture==EMPTY) { *list=NULL; return GS_OK; }
    if (fixture==OFFLINE) return GS_IO_ERROR;
    if (fixture!=NORMAL) {
        const char *names[]={"Desktop","Café Racer","Skyline","Arcade","The Observatory","Nova","Orbit","Sunset"};
        for (int i=fixture==MANY ? 7 : 0;i>=0;i--) {
            PAPP_LIST node=calloc(1,sizeof *node);
            node->next=*list;
            *list=node;
            if (fixture==MANY) node->name=strdup(names[i]);
            if (fixture==BLANK) node->name=strdup("");
            if (fixture==NEWLINE) node->name=strdup("game\naddress = x");
            if (fixture==LONG_TITLE) node->name=memset(calloc(257,1),'w',256);
        }
        return GS_OK;
    }
    char xml[]="<root><App><AppTitle>Desktop</AppTitle><ID>123</ID></App>"
               "<App><ID>456</ID><AppTitle>Test &amp; Games</AppTitle></App></root>";
    return xml_applist(xml, strlen(xml), list);
}

static void shot(const char *name) {
    if (!previews) return;
    char path[80];
    snprintf(path,sizeof path,"%s.ppm",name);
    FILE *f = fopen(path,"wb");
    assert(f);
    fprintf(f,"P6\n%d %d\n255\n",FONT_BUFFER_WIDTH,FONT_BUFFER_HEIGHT);
    for (int y=0;y<FONT_BUFFER_HEIGHT;y++) {
        unsigned char rgb[FONT_BUFFER_WIDTH][3];
        for (int x=0;x<FONT_BUFFER_WIDTH;x++) memcpy(rgb[x],pixels[y][x],3);
        assert(fwrite(rgb,1,sizeof rgb,f)==sizeof rgb);
    }
    assert(!fclose(f));
}

static void press(uint32_t key) {
    buttons=key;
    menu_update(&c,NULL,&s);
}
#define KEY(k) press(VPAD_BUTTON_##k)
static void tap(int x, int y) {
    VPADTouchData release={0}, point={.x=x,.y=y,.touched=1,.validity=VPAD_VALID};
    menu_touch_sample(&release); menu_touch_sample(&point); press(0);
}
static void tap_footer(uint32_t button) {
    for (int i=0; i<footer_count; ++i) if (footer_targets[i].button==button) {
        tap(footer_targets[i].x+footer_targets[i].width-1,650); return;
    }
    assert(!"missing footer target");
}

#include "flows.h"
#include "computers.h"
#include "switch.h"
#include "shelf_flows.h"
#include "report_flows.h"
#include "help_flows.h"
#include "locale_flows.h"
#include "lab_flows.h"
#include "tune_flows.h"
#include "live_flows.h"

int main(int argc,char **argv) {
    previews=argv[1][0]!=0;
    Font_Init();
    font_boundaries(); dense_footer();
    config_parse(0,NULL,&c);
    assert(!c.address);
    state=STATE_DISCONNECTED;
    press(0); shot("first-run"); assert(visible("Find PC")); address_flows(); first_run();
    KEY(Y); assert(page==ADDRESS); shot("address");
    KEY(R); KEY(UP); KEY(A);
    assert(state==STATE_CONNECTING && !strcmp(c.address,"192.168.1.111"));
    state=STATE_CONNECTED;
    press(0); shot("unpaired"); KEY(X); assert(page==HOME && !apps);
    KEY(A); assert(state==STATE_PAIRING);
    menu_pair("0000",NULL);
    menu_pair("0378",c.address); shot("pairing"); assert(visible("0") && visible("3") && visible("7") && visible("8"));
    state=STATE_CONNECTED; s.paired=true;
    press(0); shot("ready"); assert(visible("Play") && visible("Apps"));
    KEY(DOWN); KEY(ZR); KEY(PLUS); press(0);
    assert(decoder_page && !live_active());
    shot("home-decoder");
    KEY(Y); assert(bench.running && bench.passes==3); shot("home-repeat");
    bench.completed=1; bench.output_p99_us=28006; bench.lag_frames=1;
    press(0);
    assert(visible("Last success · texture P99  28.0 ms     One frame behind"));
    shot("decoder-output");
    KEY(B); assert(!bench.running && bench_cancelled);
    KEY(X); assert(bench.running && bench.passes==1);
    strcpy(bench.filename,"decoder-002.csv");
    bench.completed=1; bench.output_p99_us=10001; bench.p99_us=18004; bench.fps_tenths=555;
    ui_prefs.ru=true; press(0);
    assert(visible("Последний успех · текстура P99  10.0 мс     Без сдвига"));
    shot("decoder-output-ru");
    ui_prefs.ru=false; KEY(B); assert(!bench.running);
    KEY(B); KEY(B); KEY(B); assert(page==HOME && !decoder_page);
    locale_flows();
    KEY(PLUS); KEY(Y); assert(page==RECOVERY);
    shot("39-recovery"); KEY(UP); KEY(A); assert(rescue_message && !rescue_confirm);
    tap(300,380); KEY(A); assert(rescue_confirm); KEY(B); KEY(B);
    assert(page==HOME && !c.recovery && state==STATE_CONNECTED);
    tap(1100,42); assert(page==ABOUT && visible("Credits"));
    assert(visible("Human-led, AI-assisted. Built with Astra 6.3."));
    assert(visible("onesparecycle   /   25 years in software"));
    shot("about");
    tap_footer(VPAD_BUTTON_A); assert(page==CREDITS && visible("GaryOderNichts")); shot("credits");
    KEY(B); assert(page==ABOUT); KEY(B); assert(page==HOME);
    KEY(DOWN); KEY(A); KEY(A); assert(page==HOME && state==STATE_CONNECTED && visible("Play"));
    KEY(X); assert(page==APPS); shot("apps");
    KEY(DOWN); KEY(A); assert(!strcmp(c.app,"Test & Games"));
    KEY(PLUS); shot("stream");
    KEY(R); shot("tuning");
    KEY(R); shot("controls");
    for (int i=0;i<6;i++) { if (i) KEY(DOWN); KEY(RIGHT); }
    KEY(A);
    assert(c.rumble==1 && swap_buttons==1 && mouse_mode==1 && c.stream.colorRange==1 && c.localaudio==1 && autostream);
    KEY(PLUS); KEY(R); KEY(RIGHT); KEY(B); assert(c.input_poll_ms==8);
    KEY(PLUS); KEY(R); KEY(RIGHT); KEY(PLUS); assert(c.input_poll_ms==12 && !unsaved); shot("saved");
    free(c.address); free(c.app); config_parse(0,NULL,&c);
    assert(!strcmp(c.address,"192.168.1.111") && !strcmp(c.app,"Test & Games"));
    assert(c.input_poll_ms==12 && c.rumble==1 && swap_buttons==1 && mouse_mode==1 && c.stream.colorRange==1 && c.localaudio==1 && autostream);
    assert(!c.warnings && !c.dsu && !c.viewonly && !c.dsu_motion);
    for (int i=1;i<=3;i++) {
        KEY(PLUS); KEY(R); KEY(UP); KEY(DOWN);
        for (int n=0;n<5;n++) KEY(DOWN);
        assert(row==11);
        KEY(RIGHT);
        if (i==3) { shot("motion"); KEY(PLUS); } else KEY(A);
        assert(c.viewonly==(i==1) && c.dsu==(i>1) && c.dsu_motion==(i==3));
    }
    free(c.address); free(c.app); config_parse(0,NULL,&c);
    assert(c.dsu && c.dsu_motion && !c.viewonly);
    settings(); applications(); hosts(); touch_flows(); artwork_flows(); switch_flows(); shelf_flows();
    state=STATE_CONNECTED; s.currentGame=123; KEY(X); shot("resume");
    assert(is_error && !apps && visible("Resume") && !visible("Apps"));
    KEY(A); assert(state==STATE_START_STREAM);
    mock_hbl=1;
    menu_startup("Starting the Wii U network");
    assert(visible(VERSION_STRING "    /    Homebrew Launcher return    /    Hold B for Recovery"));
    shot("boot-hbl");
    mock_hbl=0;
    menu_startup("Reading warpu.conf");
    assert(visible(VERSION_STRING "    /    Wii U Menu return    /    Hold B for Recovery"));
    menu_status("Connecting",NULL,false);
    menu_status("Connection failed","Please check your host settings and try again.\r\nMake sure Sunshine is running and both devices share a network.",true);
    shot("wrapped");
    menu_status("Connecting",c.address,false); shot("connecting");
    menu_status("Unable to start","Cannot create keys on the SD card.",true); shot("error");
    state=STATE_DISCONNECTED; s.currentGame=0;
    c.profiles.sectioned=true;
    struct host_profile *profile=&c.profiles.hosts[c.host_index];
    strcpy(profile->name,"Den PC"); profile->protocol=HOST_STEAM;
    notice("",false); press(0);
    assert(visible("Start Steam") && visible("Steam Remote Play"));
    shot("steam-profile");
    KEY(A); assert(state==STATE_START_STEAM);
    state=STATE_DISCONNECTED; KEY(ZR); assert(state==STATE_CONNECTING);
    saved_profile_flow();
    computer_flows();
    lab_flows();
    help_flows();
    menu_close(); state=STATE_DISCONNECTED;
    KEY(STICK_R); tap_footer(VPAD_BUTTON_Y);
    assert(page==DOCTOR && visible("WarpU Doctor") && !doctor_sd);
    KEY(X); assert(doctor_sd==1 && !fopen("testconf/.warpu-write-test","rb"));
    shot("39-doctor");
    KEY(DOWN); KEY(DOWN); KEY(DOWN); assert(visible("No session data"));
    have_report=true;
    mock_trial=(TrialResult){.video_draws=100,.audio_blocks=42};
    KEY(UP); KEY(DOWN); assert(visible("Video and audio"));
    mock_trial.audio_blocks=0;
    KEY(DOWN); assert(visible("Video only"));shot("39-doctor-pad");
    KEY(A); assert(page==HELP && help.topic==H_TEST);
    KEY(B); assert(page==HOME);
    have_report=false; mock_trial=(TrialResult){0};
    trial_flows();
    tune_flows();
    live_flows();
    quick_reset(false,true);
    uint32_t chord=VPAD_BUTTON_L|VPAD_BUTTON_R|VPAD_BUTTON_PLUS;
    assert(quick_input(chord,chord) && quick_input(0,0));
    quick_canvas=true;
    assert(quick_prepare() && visible("Resume") && visible("Quit host app"));
    progress=32;
    assert(quick_prepare() && visible("Test 17 / 60 s"));
    shot("quick-controls");
    progress=TRIAL_WAITING;
    assert(quick_prepare() && visible("Waiting for video"));
    progress=0;
    assert(quick_prepare() && visible("Warmup 0 / 15 s"));
    progress=TRIAL_TOTAL;
    assert(quick_prepare() && visible("Test complete"));
    lease=DSU_WAITING;
    assert(quick_prepare() && visible("Waiting for DSU"));
    lease=DSU_SUBSCRIBED;
    assert(quick_prepare() && visible("DSU subscribed"));
    shot("switch-quick");
    lease=DSU_INACTIVE;
    assert(quick_prepare() && !visible("DSU subscribed"));
    assert(quick_input(VPAD_BUTTON_UP,VPAD_BUTTON_UP));
    assert(quick_input(VPAD_BUTTON_A,VPAD_BUTTON_A));
    assert(quick_prepare() && visible("Quit host app?"));
    shot("confirm-quit");
    free(c.address); free(c.app); menu_close();
    Font_Deinit(); free(font_data);
    printf("Navigation OK, %d frames and %d labels checked\n",frames,checked);
}

enum DsuStatus dsu_status(void) { return lease; }
