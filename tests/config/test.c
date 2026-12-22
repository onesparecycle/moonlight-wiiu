#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int disable_gamepad, swap_buttons, autostream;
mouse_modes mouse_mode;
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION s) { memset(s,0,sizeof *s); }
static void clear(CONFIGURATION *c) { free(c->address); free(c->app); }
int main(int argc, char **argv) {
  CONFIGURATION c;
  assert(argc==2);
  config_parse(0,NULL,&c);
  assert(!c.address && c.app && !c.warnings && c.logs==2 && !c.dsu && !c.dsu_motion);
  assert(mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==0);
  assert(config_file_parse(argv[1], &c));
  assert(!c.warnings && c.stream.width==854 && c.stream.height==480 && c.stream.fps==60);
  assert(mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==0);
  clear(&c);
  FILE *fp=fopen("sd/moonlight-ng.conf","wb");
  assert(fp);
  fputs("\xef\xbb\xbf# Preserved note\r\nAddress=192.168.1.11\r\naddress=mac.local\n"
        "default_host=2\naddress = 10.1.2.999\napp = Steam Big Picture\r\n"
        "audio_samples=512\naudio_samples=999\nbitrate=-1\npacketsize=1393\n"
        "input_poll_ms=4\nvideo_buffer_kib=1024\ninput_poll_ms=0\noverlay=1\nunknown=1\n"
        "dsu=on\ndsu_motion=1\nviewonly=on\nviewonly=no\nrumble=YeS\ncolor_range=Full\nmouse_mode=absolute\n"
        "absolute_positioning=false\nmouse_mode=touchscreen\nabsolute_positioning=TrUe\n"
        "absolute_positioning=broken\nmouse_mode=broken\npointer_slop=24\npointer_slop=-1\npointer_slop=25\npointer_slop=6x\n"
        "backlog_ms=50\nbacklog_ms=11\nadaptive_poll=yes\nlatest_frame=1\nswap_buttons=true\nremote=no\nfps=61\n",fp);
  for(int i=0;i<2000;++i) fputc('x',fp);
  fputs("\ngamepad_only=true",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(c.backlog_ms==50 && c.adaptive_poll);
  assert(c.warnings==13 && c.host_count==2 && c.host_index==1 && !strcmp(c.address,"mac.local"));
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
  assert(c.backlog_ms==50 && c.adaptive_poll);
  assert(!c.warnings && c.host_index==0 && c.video_buffer_kib==1024 && !strcmp(c.address,"192.168.1.11") && c.host_count==2);
  assert(!strcmp(c.app,"Test #1 = \"A\"") && swap_buttons && c.rumble && c.latest_frame);
  assert(mouse_mode==MOUSE_MODE_ABSOLUTE && pointer_slop==24);
  assert(config_save_ui(&c));
  clear(&c);
  assert(unlink("sd/moonlight-ng.conf")==0);
  config_parse(0,NULL,&c);
  assert(c.dsu && c.dsu_motion && c.warnings==1 && c.host_count==2 && c.host_index==0);
  assert(mouse_mode==MOUSE_MODE_ABSOLUTE && pointer_slop==24);
  clear(&c);
  fp=fopen("sd/moonlight-ng.conf","wb");
  assert(fp);
  fputs("mouse_mode=touchscreen\nabsolute_positioning=false\npointer_slop=7\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(!c.warnings && mouse_mode==MOUSE_MODE_RELATIVE && pointer_slop==7);
  clear(&c);
  fp=fopen("sd/moonlight-ng.conf","ab");
  assert(fp);
  fputs("mouse_mode=touchscreen\npointer_slop=0\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(!c.warnings && mouse_mode==MOUSE_MODE_TOUCHSCREEN && pointer_slop==0);
  clear(&c);
  fp=fopen("sd/moonlight-ng.conf","wb");
  assert(fp);
  fputs("address=192.168.01.4\naddress=192.168.1\naddress=256.0.0.1\n"
        "address=host..lan\naddress=-host.local\naddress=host-.lan\n"
        "address=http://example.local\naddress=host:47989\n"
        "address=10.12.0.1\naddress=mac-mini.local\naddress=desktop.lan.\n",fp);
  fclose(fp);
  config_parse(0,NULL,&c);
  assert(c.warnings==8 && c.host_count==3 && !strcmp(c.address, "10.12.0.1"));
  clear(&c);
  puts("Config round trip, validation, host selection and recovery passed.");
}
