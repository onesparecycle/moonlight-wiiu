// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int disable_gamepad, swap_buttons, autostream;
mouse_modes mouse_mode;
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION s) { memset(s,0,sizeof *s); }

static void profile(const CONFIGURATION *c, int n, const char *app, int dsu_mode)
{
    assert(c->host_index==n && !c->warnings && !autostream);
    assert(c->address && !strcmp(c->address,"192.168.1.40"));
    assert(config_host_protocol(c)==HOST_SUNSHINE && !strcmp(c->app,app));
    assert(!c->viewonly && !disable_gamepad && c->dsu==dsu_mode && !c->dsu_motion);
    assert(c->stream.width==854 && c->stream.height==480 && c->stream.fps==60);
    assert(c->stream.bitrate==3500 && c->stream.packetSize==1392);
    assert(c->stream.streamingRemotely==STREAM_CFG_LOCAL && c->overlay==2 && c->logs==2);
}

int main(int argc, char **argv)
{
    CONFIGURATION c;
    assert(argc==3);
    for (int i=1;i<=2;++i) {
        config_parse(0,NULL,&c);
        assert(config_file_parse(argv[i],&c) && c.host_count==i);
        profile(&c,0,"Desktop",0);
        if (i==2) {
            assert(config_select_host(&c,1));
            profile(&c,1,"Switch - Lichii",1);
            assert(config_save_ui(&c));
            free(c.address); free(c.app);
            config_parse(0,NULL,&c);
            profile(&c,1,"Switch - Lichii",1);
            assert(config_select_host(&c,0));
            profile(&c,0,"Desktop",0);
        }
        free(c.address); free(c.app);
    }
    puts("WarpU examples passed direct, same-PC DSU, save, reload and return to Direct");
}
