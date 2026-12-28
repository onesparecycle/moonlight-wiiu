#include "config.h"
#include "wiiu/home_feedback.h"
#include "../../libgamestream/home_mode.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int disable_gamepad, swap_buttons, autostream;
mouse_modes mouse_mode;
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION s) { memset(s,0,sizeof *s); }
static void clear(CONFIGURATION *c) { free(c->address); free(c->app); }
static void write_config(const char *text) {
  FILE *fp = fopen("sd/warpu.conf", "wb");
  assert(fp && fputs(text, fp) >= 0 && !fclose(fp));
}

static void display_colors(void) {
  CONFIGURATION c;
  write_config("[general]\naudio_ax=true\n[host.fast]\naddress=one.local\npreset=audio-fast\n");
  config_parse(0,NULL,&c);
  assert(!c.warnings && !c.audio_ax && c.audio_samples==256 && c.audio_queue_ms==20);
  clear(&c);
  write_config("address=one.local\naddress=two.local\ncolor_range=full\n");
  config_parse(0,NULL,&c);
  assert(!c.warnings && !c.video_levels && !c.video_matrix && c.stream.colorRange==COLOR_RANGE_FULL);
  assert(c.chroma_filter==2 && !c.home_check_tv);
  assert(home_capable(true,true,false,"1"));
  assert(!home_capable(false,true,false,"1") && !home_capable(true,false,false,"1"));
  assert(!home_capable(true,true,true,"1") && !home_capable(true,true,false,"2"));
  assert(!home_capable(true,true,false,NULL));
  assert(home_tv_request(true,true,false,1280,720,60) && home_tv_request(true,true,false,1920,1080,60));
  assert(!home_tv_request(false,true,false,1280,720,60) && !home_tv_request(true,false,false,1280,720,60));
  assert(!home_tv_request(true,true,true,1280,720,60) && !home_tv_request(true,true,false,854,480,60));
  assert(!home_tv_request(true,true,false,1920,1080,30));
  assert(home_tv_result("supported")==1 && home_tv_result("unsupported")==0);
  assert(home_tv_result(NULL)==-1 && home_tv_result("unknown")==-1);
  assert(!c.home_feedback && home_trial_id("2147483647")==2147483647);
  assert(!home_trial_id("2147483648") && !home_trial_id("1x") && !home_trial_id("0") && !home_trial_id(NULL));
  uint32_t last=0;
  unsigned char report[56];
  LiveWindow w={.window=4,.fps=59,.span_ms=1000};
  assert(!home_feedback_pack(w,42,&last,report));
  w.submitted=60;
  assert(!home_feedback_pack(w,0,&last,report));
  assert(home_feedback_pack(w,0x12345678,&last,report));
  assert(report[0]==1 && report[4]==0x78 && report[7]==0x12 && report[8]==4 && report[12]==59 && report[52]==232 && report[53]==3);
  assert(!home_feedback_pack(w,42,&last,report));
  c.home_feedback=1;
  c.home_check_tv=1;
  c.chroma_filter=1;
  c.video_levels=1;
  c.video_matrix=2;
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && c.home_check_tv && c.home_feedback && c.chroma_filter==1 && c.video_levels==1 && c.video_matrix==2 && c.stream.colorRange==COLOR_RANGE_FULL);
  assert(config_set_protocol(&c,HOST_STEAM));
  c.video_levels=3;
  c.video_matrix=0;
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && c.video_levels==3 && !c.video_matrix);
  assert(config_select_host(&c,1) && c.video_levels==1 && c.video_matrix==2);
  clear(&c);

  write_config("[general]\nwidth=960\nheight=540\nvideo_levels=Limited\nvideo_matrix=BT709\n"
               "[host.one]\naddress=one.local\npreset=custom\n"
               "[host.two]\naddress=two.local\npreset=custom\nvideo_levels=auto\n"
               "[preset.custom]\nvideo_levels=full\nvideo_matrix=bt601\n"
               "video_levels=auto1\nvideo_matrix=bt2020\n");
  config_parse(0,NULL,&c);
  assert(c.warnings==2 && c.video_levels==2 && c.video_matrix==1);
  assert(c.stream.width==960 && c.stream.height==540 && c.stream.colorRange==COLOR_RANGE_LIMITED);
  c.video_matrix=2;
  assert(config_select_host(&c,1) && !c.video_levels && c.video_matrix==1);
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && !c.video_levels && c.video_matrix==1);
  assert(config_select_host(&c,0) && c.video_levels==2 && c.video_matrix==2);
  clear(&c);
}

static void discovered_profiles(void) {
  CONFIGURATION c;
  write_config("[general]\nauto_discover=no\n[host.play]\nprotocol=steam\naddress=192.168.10.8\n");
  config_parse(0,NULL,&c);
  assert(!c.warnings && !c.auto_discover);
  assert(!config_add_sunshine(&c,"bad name.local"));
  assert(config_add_sunshine(&c,"mac-mini.local"));
  assert(c.host_count==2 && c.host_index==1 && config_host_protocol(&c)==HOST_SUNSHINE);
  assert(!strcmp(c.hosts[0],"192.168.10.8") && config_save_ui(&c));
  clear(&c);
  config_parse(0,NULL,&c);
  assert(c.host_index==1 && c.host_count==2 && !c.warnings && !c.auto_discover);
  assert(config_add_sunshine(&c,"MAC-MINI.LOCAL.") && c.host_count==2);
  assert(config_select_host(&c,0) && config_host_protocol(&c)==HOST_STEAM);
  assert(config_add_sunshine(&c,"192.168.10.8") && c.host_count==3);
  assert(config_host_protocol(&c)==HOST_SUNSHINE);
  for (int i=3;i<MAX_HOSTS;i++) {
    char name[32]; snprintf(name,sizeof name,"new%d.local",i);
    assert(config_add_sunshine(&c,name));
  }
  assert(!config_add_sunshine(&c,"extra.local") && c.host_count==MAX_HOSTS);
  assert(config_add_sunshine(&c,"mac-mini.local") && c.host_index==1);
  clear(&c);
}

static void profiles(void) {
  CONFIGURATION c;
  write_config("# Preserve this comment\n"
               "[general]\ndefault_host=theater\napp=Desktop\nwidth=1280\nheight=720\n"
               "mouse_mode=absolute\npointer_slop=3\n"
               "[host.handheld]\naddress=192.168.1.11\nname=Handheld Sofa\n"
               "preset=portable\napp=Indie Game\nwidth=960\n"
               "[host.theater]\naddress=192.168.1.22\nprotocol=steam\n"
               "preset=balanced\napp=Big Picture\nbitrate=-1\n"
               "[preset.portable]\nbitrate=-1\nheight=480\nfps=30\n"
               "input_poll_ms=4\nswap_buttons=yes\nmouse_mode=touchscreen\npointer_slop=8\n"
               "backlog_ms=50\nadaptive_poll=true\n");
  config_parse(0, NULL, &c);
  assert(c.warnings == 0 && c.host_count == 2 && c.host_index == 1);
  assert(config_host_protocol(&c) == HOST_STEAM);
  assert(!strcmp(config_host_name(&c), "theater"));
  assert(!strcmp(c.address, "192.168.1.22") && !strcmp(c.app, "Big Picture"));
  assert(c.stream.width == 854 && c.stream.height == 480 && c.stream.bitrate == 3000);
  assert(mouse_mode == MOUSE_MODE_ABSOLUTE && pointer_slop == 3 && !swap_buttons);
  assert(!c.backlog_ms && !c.adaptive_poll);
  assert(config_select_host(&c, 0));
  assert(config_host_protocol(&c) == HOST_SUNSHINE);
  assert(!strcmp(config_host_name(&c), "Handheld Sofa"));
  assert(!strcmp(c.app, "Indie Game") && c.stream.width == 960 && c.stream.height == 480);
  assert(c.stream.bitrate == 5000 && c.input_poll_ms == 4);
  assert(mouse_mode == MOUSE_MODE_TOUCHSCREEN && pointer_slop == 8 && swap_buttons);
  assert(c.backlog_ms == 50 && c.adaptive_poll);
  c.backlog_ms = 80;
  free(c.app);
  c.app = strdup("New #1 = \"Game\"");
  c.stream.fps = 60;
  c.rumble = 1;
  assert(config_select_host(&c, 1));
  assert(!c.rumble && c.stream.fps == 60 && !strcmp(c.app, "Big Picture"));
  assert(config_select_host(&c, 0));
  assert(c.rumble && c.stream.fps == 60 && c.stream.bitrate == 10000);
  assert(config_select_host(&c, 1));
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0, NULL, &c);
  assert(!c.warnings && c.host_index == 1 && config_host_protocol(&c) == HOST_STEAM);
  assert(config_select_host(&c, 0));
  assert(!strcmp(c.app, "New #1 = \"Game\"") && c.rumble && c.stream.bitrate == 10000);
  assert(c.backlog_ms == 80 && c.adaptive_poll);
  clear(&c);

  write_config("[general]\nautostream=true\ndefault_host=missing\n"
               "[host.working]\naddress=192.168.1.22\n"
               "[host.missing]\naddress=999.0.0.0\n"
               "[unknown]\nautostream=true\naddress=192.168.1.33\n");
  config_parse(0, NULL, &c);
  assert(c.warnings > 0 && c.host_count == 1 && c.host_index == 0 && !autostream);
  clear(&c);

  write_config("[general]\ndefault_host=2\nautostream=true\n"
               "[host.valid-a]\naddress=192.168.1.11\n"
               "[host.incomplete]\n"
               "[host.valid-c]\naddress=192.168.1.33\n");
  config_parse(0, NULL, &c);
  assert(c.warnings == 2 && c.host_count == 2 && c.host_index == 0 && !autostream);
  clear(&c);

  write_config("[general]\ndefault_host=desk\nautostream=true\n"
               "[host.desk]\naddress=192.168.1.11\nprotocol=\n");
  config_parse(0, NULL, &c);
  assert(c.warnings == 1 && c.host_count == 1 && !autostream);
  clear(&c);

  write_config("# Preserved through recovery\n[general]\nautostream=true\ndefault_host=second\n"
               "[host.first]\naddress=192.168.1.11\npreset=gamepad-fast\n"
               "[host.second]\naddress=192.168.1.22\npreset=tv-quality\n");
  config_parse(0, NULL, &c);
  assert(!c.warnings && autostream && c.host_index == 1 && c.stream.height == 720);
  assert(config_select_host(&c, 0) && c.gamepad_only && c.latest_frame && c.input_poll_ms == 4);
  assert(rename("sd/warpu.conf", "sd/warpu.conf.bak") == 0);
  clear(&c);
  config_parse(0, NULL, &c);
  assert(c.warnings == 1 && c.host_index == 1 && !autostream);
  assert(config_save_ui(&c));
  FILE *recovered = fopen("sd/warpu.conf", "rb");
  char line[128];
  assert(recovered && fgets(line, sizeof line, recovered) && !fclose(recovered));
  assert(!strcmp(line, "# Preserved through recovery\n"));
  clear(&c);
  config_parse(0, NULL, &c);
  assert(!c.warnings && c.host_index == 1 && !autostream);
  clear(&c);

  write_config("address=192.168.1.11\nautostream=true\ndefault_host=1\n");
  FILE *malformed = fopen("sd/warpu.conf", "ab");
  assert(malformed);
  fputs("default_host=", malformed);
  for (int i = 0; i < 2048; ++i) fputc('x', malformed);
  assert(!fclose(malformed));
  config_parse(0, NULL, &c);
  assert(c.warnings == 1 && c.host_count == 1 && !autostream);
  clear(&c);

  write_config("address=192.168.1.11\nautostream=true\ndefault_host=8\n");
  config_parse(0, NULL, &c);
  assert(c.warnings == 1 && c.host_index == 0 && !autostream);
  clear(&c);

  write_config("address=192.168.1.11\n[host.host-1]\naddress=192.168.1.22\n");
  config_parse(0, NULL, &c);
  assert(!c.warnings && c.host_count == 2 && !config_host_name(&c));
  free(c.address);
  c.address = strdup("192.168.1.33");
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0, NULL, &c);
  assert(!c.warnings && c.host_count == 2 && c.host_index == 0);
  assert(!strcmp(c.address, "192.168.1.33") && !strcmp(config_host_name(&c), "host-2"));
  assert(config_select_host(&c, 1) && !strcmp(config_host_name(&c), "host-1"));
  clear(&c);
}

int main(int argc, char **argv) {
  CONFIGURATION c;
  assert(argc==2);
  config_parse(0,NULL,&c);
  assert(!c.audio_ax && !c.display_age_ms);
  assert(!c.address && c.app && !c.warnings && c.logs==2 && !c.dsu && !c.dsu_motion);
  assert(mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==0);
  assert(config_file_parse(argv[1], &c));
  assert(!c.video_levels && !c.video_matrix);
  assert(!c.warnings && c.stream.width==854 && c.stream.height==480 && c.stream.fps==60);
  assert(mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==0);
  clear(&c);
  FILE *fp=fopen("sd/warpu.conf","wb");
  assert(fp);
  fputs("\xef\xbb\xbf# Preserved note\r\nAddress=192.168.1.11\r\naddress=mac.local\n"
        "default_host=2\naddress = 10.1.2.999\napp = Steam Big Picture\r\n"
        "audio_samples=512\naudio_samples=999\nbitrate=-1\npacketsize=1393\n"
        "input_poll_ms=4\nvideo_buffer_kib=1024\ninput_poll_ms=0\noverlay=1\nunknown=1\n"
        "dsu=on\ndsu_motion=1\nviewonly=on\nviewonly=no\nrumble=YeS\ncolor_range=Full\nmouse_mode=absolute\n"
        "absolute_positioning=false\nmouse_mode=touchscreen\nabsolute_positioning=TrUe\n"
        "absolute_positioning=broken\nmouse_mode=broken\npointer_slop=24\npointer_slop=-1\npointer_slop=25\npointer_slop=6x\n"
        "display_age_ms=25\naudio_ax=true\n"
        "latest_frame=1\nswap_buttons=true\nremote=no\nfps=61\n",fp);
  for(int i=0;i<2000;++i) fputc('x',fp);
  fputs("\ngamepad_only=true",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(c.warnings==12 && c.host_count==2 && c.host_index==1 && !strcmp(c.address,"mac.local"));
  assert(!strcmp(c.app,"Steam Big Picture") && c.stream.bitrate==3000 && c.stream.packetSize==1392);
  assert(c.video_buffer_kib==1024 && c.overlay==1 && c.audio_samples==512 && c.input_poll_ms==4 && !c.viewonly && c.rumble);
  assert(c.latest_frame && c.gamepad_only && c.stream.colorRange==COLOR_RANGE_FULL);
  assert(c.stream.streamingRemotely==STREAM_CFG_LOCAL && swap_buttons && mouse_mode==MOUSE_MODE_ABSOLUTE);
  assert(pointer_slop==24);
  assert(!config_select_host(&c,2) && config_select_host(&c,0));
  free(c.app); c.app=strdup("Test #1 = \"A\"");
  assert(config_save_ui(&c));
  clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && c.host_index==0 && c.video_buffer_kib==1024 && !strcmp(c.address,"192.168.1.11") && c.host_count==2);
  assert(c.audio_ax && c.display_age_ms == 25);
  assert(!strcmp(c.app,"Test #1 = \"A\"") && swap_buttons && c.rumble && c.latest_frame);
  assert(mouse_mode==MOUSE_MODE_ABSOLUTE && pointer_slop==24);
  assert(config_save_ui(&c));
  clear(&c);
  assert(unlink("sd/warpu.conf")==0);
  config_parse(0,NULL,&c);
  assert(c.dsu && c.dsu_motion && c.warnings==1 && c.host_count==2 && c.host_index==0);
  assert(mouse_mode==MOUSE_MODE_ABSOLUTE && pointer_slop==24);
  clear(&c);
  fp=fopen("sd/warpu.conf","wb");
  assert(fp);
  fputs("mouse_mode=touchscreen\nabsolute_positioning=false\npointer_slop=7\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(!c.warnings && mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==7);
  clear(&c);
  fp=fopen("sd/warpu.conf","ab");
  assert(fp);
  fputs("mouse_mode=touchscreen\npointer_slop=0\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(!c.warnings && mouse_mode==MOUSE_MODE_TOUCHSCREEN && pointer_slop==0);
  clear(&c);
  fp=fopen("sd/warpu.conf","wb");
  assert(fp);
  fputs("address=192.168.01.4\naddress=192.168.1\naddress=256.0.0.1\n"
        "address=host..lan\naddress=-host.local\naddress=host-.lan\n"
        "address=http://example.local\naddress=host:47989\n"
        "address=10.12.0.1\naddress=mac-mini.local\naddress=desktop.lan.\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(c.warnings==8 && c.host_count==3 && !strcmp(c.address, "10.12.0.1"));
  clear(&c);
  profiles();
  display_colors();
  write_config("[general]\naudio_ax=off\ndisplay_age_ms=11\n[host.one]\naddress=desk.local\naudio_ax=yes\ndisplay_age_ms=8\n[host.two]\naddress=other.local\ndisplay_age_ms=251\naudio_ax=unknown\n");
  config_parse(0,NULL,&c);
  assert(c.warnings==2 && c.audio_ax && c.display_age_ms==8);
  assert(config_select_host(&c,1) && !c.audio_ax && c.display_age_ms==11);
  clear(&c);
  write_config("[general]\ndisplay_age_ms=-1\n[host.one]\naddress=desk.local\ndisplay_age_ms=-2\n[host.two]\naddress=other.local\ndisplay_age_ms=0\n");
  config_parse(0,NULL,&c);
  assert(c.warnings==1 && c.display_age_ms==-1);
  assert(config_select_host(&c,1) && c.display_age_ms==0);
  clear(&c);
  discovered_profiles();
  write_config("address=good.local\napp=Saved\nfps=60\nautostream=yes\nmouse_mode=absolute\n"
               "video_levels=legacy\nvideo_matrix=bt709\n");
  config_parse(0,NULL,&c);
  assert(config_mark_good(&c));
  clear(&c);
  write_config("address=bad.local\napp=Bad\nfps=60\naudio_ax=yes\nautostream=yes\n");
  config_safe_start(&c);
  assert(c.recovery && !c.address && c.stream.fps==30 && !autostream && !c.audio_ax && !c.auto_discover);
  assert(!config_save_ui(&c));
  assert(config_recall(&c,RESTORE_GOOD) && !strcmp(c.address,"good.local") && !strcmp(c.app,"Saved"));
  assert(c.video_levels==3 && c.video_matrix==2);
  assert(!autostream && mouse_mode==MOUSE_MODE_ABSOLUTE && c.recovery);
  assert(config_recall(&c,RESTORE_CURRENT) && !strcmp(c.address,"bad.local") && !autostream);
  assert(!c.video_levels && !c.video_matrix);
  fp=fopen("sd/warpu.conf.good","wb"); assert(fp);
  fputs("address=invalid\nmouse_mode=absolute\nfps=0\n",fp);fclose(fp);
  assert(!config_recall(&c,RESTORE_GOOD) && !strcmp(c.address,"bad.local") && mouse_mode==MOUSE_MODE_RELATIVE);
  assert(!config_save_ui(&c) && config_commit_recovery(&c) && !c.recovery);
  assert(config_recall(&c,RESTORE_BACKUP) && !strcmp(c.app,"Bad"));
  clear(&c);
  // Recovery may change the default host through Computers or Games.
  // Neither shared nor explicit auto-start should silently follow that switch.
  write_config("[general]\nautostream=yes\n[host.first]\naddress=first.local\n"
               "[host.second]\naddress=second.local\nautostream=yes\n"
               "[host.third]\naddress=third.local\n[host.other]\naddress=other.local\n");
  config_safe_start(&c);
  assert(config_recall(&c,RESTORE_CURRENT) && !autostream);
  assert(config_select_host(&c,1) && !autostream);
  assert(config_select_host(&c,2) && !autostream);
  assert(config_commit_recovery(&c)); clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && c.host_index==2 && !autostream);
  assert(config_select_host(&c,3) && autostream); // untouched outside recovery
  clear(&c);
  write_config("address=192.168.9.4\naddress=192.168.9.8\napp=Custom\nbitrate=4200\n");
  config_parse(0,NULL,&c);
  assert(config_set_protocol(&c,HOST_STEAM) && c.profiles.sectioned);
  c.stream.bitrate=2700;assert(config_save_ui(&c));clear(&c);
  config_parse(0,NULL,&c);
  assert(!c.warnings && config_host_protocol(&c)==HOST_STEAM && c.stream.bitrate==2700);
  assert(config_select_host(&c,1) && config_host_protocol(&c)==HOST_SUNSHINE);
  assert(c.stream.bitrate==4200 && !strcmp(c.app,"Custom"));clear(&c);
  puts("Config round trip, validation, host profiles, presets and recovery passed.");
}
