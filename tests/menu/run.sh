#!/bin/bash
# Linux, DejaVu Sans, FreeType and Expat. The GPU and host are mocked.
set -eu
cd "$(dirname "$0")/../.."
repo="$PWD"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
cat > nav.c <<'END'
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include "font.h"

static FT_Library ft_lib = NULL;
static FT_Face ft_face   = NULL;
static uint8_t font_r = 255, font_g = 255, font_b = 255, font_a = 255;
static unsigned char pixels[1280*720*4];
#define GX2RLockSurfaceEx(...) pixels
#define GX2RUnlockSurfaceEx(...) ((void)0)
static struct {struct {int pitch; int imageSize;} surface;} fontTexture={{1280,1280*720*4}};
void Font_Draw_TVDRC(void) {}
END
sed -n '/^static uint8_t \*canvas;/,$p' "$repo"/src/wiiu/font.c >> nav.c
sed -n '/^#define VERSION_STRING/,/^};/p' "$repo"/src/wiiu/wiiu.h >> nav.c
grep -o 'VPAD_BUTTON_[A-Z]*' "$repo"/src/wiiu/menu.c| sort -u | awk '{print "#define "$1" (1<<"NR")"}' >> nav.c
cat >> nav.c <<'END'
#include "menu.h"
#include <errors.h>
_Atomic int state;
int is_error;
int autostream, swap_buttons;
mouse_modes mouse_mode;
char message_buffer[1024];
uint32_t buttons;
uint32_t wiiu_input_buttons_triggered(void){return buttons;}
END
sed -n '/^#define COUNT/,$p' "$repo"/src/wiiu/menu.c >> nav.c
cat >> nav.c <<'END'
#include <assert.h>
int disable_gamepad;
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION c){memset(c,0,sizeof *c);}
int gs_applist(GS_CLIENT hnd,const SERVER_DATA *s,PAPP_LIST *list){
    char apps_xml[]="<root><App><AppTitle>Desktop</AppTitle><ID>123</ID></App><App><ID>456</ID><AppTitle>Test &amp; Games</AppTitle></App></root>";
    return xml_applist(apps_xml, strlen(apps_xml), list);
}
#define KEY(k) do{buttons=VPAD_BUTTON_##k;menu_update(&c,NULL,&s);}while(0)
int main(){
    assert(!FT_Init_FreeType(&ft_lib));
    assert(!FT_New_Face(ft_lib,"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",0,&ft_face));
    CONFIGURATION c={0};
    config_parse(0, NULL, &c);
    assert(c.address==NULL);
    SERVER_DATA s={.paired=true};
    state=STATE_DISCONNECTED;
    KEY(A);
    assert(page==ADDRESS);
    KEY(R);KEY(UP);KEY(A);
    assert(state==STATE_CONNECTING);
    assert(!strcmp(c.address, "192.168.1.111"));
    state=STATE_CONNECTED;
    KEY(X);assert(page==APPS);KEY(DOWN);KEY(A);assert(!strcmp(c.app,"Test & Games"));
    KEY(PLUS);KEY(R);KEY(R);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);
    KEY(DOWN);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);KEY(DOWN);KEY(RIGHT);
    KEY(A);
    assert(c.rumble==1&&swap_buttons==1&&mouse_mode==1&&c.stream.colorRange==1&&c.localaudio==1&&autostream);
    KEY(PLUS);KEY(R);KEY(RIGHT);KEY(B);assert(c.input_poll_ms==8);
    KEY(PLUS);KEY(R);KEY(RIGHT);KEY(PLUS);assert(c.input_poll_ms==12);assert(!unsaved);
    free(c.address);free(c.app);
    config_parse(0,NULL,&c);
    assert(!strcmp(c.address,"192.168.1.111")&&!strcmp(c.app,"Test & Games"));
    assert(c.input_poll_ms==12&&c.rumble==1&&swap_buttons==1&&mouse_mode==1&&c.stream.colorRange==1&&c.localaudio==1&&autostream);
    assert(!c.warnings);
    assert(!c.dsu && !c.viewonly && !c.dsu_motion);
    KEY(PLUS);KEY(R);KEY(UP);KEY(DOWN);
    for(int i=0;i<5;i++){KEY(DOWN);}
    assert(row==11);
    KEY(RIGHT);KEY(A);assert(c.viewonly&&!c.dsu);
    KEY(PLUS);KEY(R);for(int i=0;i<5;i++){KEY(DOWN);}
    KEY(RIGHT);KEY(A);assert(c.dsu&&!c.viewonly&&!c.dsu_motion);
    KEY(PLUS);KEY(R);for(int i=0;i<5;i++){KEY(DOWN);}
    KEY(RIGHT);KEY(PLUS);assert(c.dsu&&c.dsu_motion&&!c.viewonly);
    free(c.address);free(c.app);config_parse(0,NULL,&c);
    assert(c.dsu&&c.dsu_motion&&!c.viewonly);
    free(c.address); free(c.app); menu_close();
    FT_Done_Face(ft_face);FT_Done_FreeType(ft_lib);puts("Navigation OK");
}
END
cc -g -O1 -fsanitize=address,undefined -I"$repo/src/wiiu" -I"$repo/libgamestream" \
  -I"$repo/third_party/moonlight-common-c/src" -idirafter "${FREETYPE_HEADERS:-/usr/include/freetype2}" \
  nav.c "$repo/src/config.c" "$repo/libgamestream/xml.c" "$repo/libgamestream/set_error.c" \
  '-DMOONLIGHT_WIIU_PATH="testconf"' -lm -l:libfreetype.so.6 -lexpat -o nav
ASAN_OPTIONS=detect_leaks=0 ./nav
