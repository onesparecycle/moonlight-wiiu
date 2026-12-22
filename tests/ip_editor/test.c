// SPDX-License-Identifier: GPL-3.0-or-later
#include "ip_editor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static IpEditor e;
#define input(...) ip_editor_update(&e, &(IpInput){__VA_ARGS__})
#define tap(px,py) input(.tap=true,.x=px,.y=py)
#define press(btn) input(.fresh=true,.wheel.pressed=IP_WHEEL_##btn)

int main(void)
{
    const IpNetwork local={{10,5,8,90},{255,255,255,128}};
    const char *saved[]={"10.5.8.46","9.9.9.9","host.test"};
    ip_editor_open(&e,NULL,&local,saved,3);
    assert(e.count==4 && e.wheel.cursor==3);
    assert(!memcmp(e.wheel.octet,(uint8_t[]){10,5,8,100},4));
    assert(input(.fresh=true)==IP_IDLE);
    assert(input(.next_hint=true)==IP_REDRAW && e.wheel.octet[3]==46);
    assert(input(.next_hint=true)==IP_REDRAW && e.wheel.octet[0]==9);
    assert(input(.accept=true)==IP_REDRAW && e.mode==IP_CONFIRM);
    assert(input(.back=true)==IP_REDRAW && e.mode==IP_ROLL);
    assert(input(.accept=true)==IP_REDRAW && input(.accept=true)==IP_CONNECT);
    ip_editor_open(&e,"10.5.8.90",&local,saved,3);
    assert(input(.accept=true)==IP_REDRAW && e.mode==IP_ROLL);
    assert(press(UP)==IP_REDRAW && input(.accept=true)==IP_CONNECT);
    assert(input(.keyboard=true)==IP_KEYBOARD && input(.back=true)==IP_CANCEL);
    ip_editor_open(&e,"10.5.8.127",&local,NULL,0);
    assert(tap(1110,660)==IP_REDRAW && e.mode==IP_ROLL);
    assert(tap(100,300)==IP_REDRAW && e.dragging && !e.wheel.cursor);
    assert(input(.touch_fresh=true,.touched=true,.y=210)==IP_IDLE);
    assert(input(.touch_fresh=true,.touched=true,.valid=true,.y=264)==IP_REDRAW);
    assert(e.wheel.octet[0]==7 && e.edited==1);
    assert(input(.fresh=true,.wheel.pressed=IP_WHEEL_RIGHT)==IP_IDLE);
    input(.touch_fresh=true);
    assert(!e.dragging && e.wheel.offset==0);
    assert(tap(100,300)==IP_REDRAW);
    assert(input(.fresh=true,.wheel.now_ms=200,.wheel.pressed=IP_WHEEL_RIGHT)==IP_REDRAW);
    assert(e.wheel.cursor==1 && !e.dragging);
    ip_editor_open(&e,"192.168.0.1",NULL,NULL,0);
    assert(tap(100,209)==IP_REDRAW && e.wheel.octet[0]==193);
    assert(tap(100,375)==IP_REDRAW && e.wheel.octet[0]==192);
    assert(input(.digits=true)==IP_REDRAW && e.mode==IP_DIGITS);
    e.key=1; input(.accept=true);
    e.key=4; input(.accept=true);
    e.key=5; input(.accept=true);
    assert(e.invalid && e.number==25);
    e.key=4; input(.accept=true);
    assert(!e.invalid && e.number==255);
    assert(input(.back=true)==IP_REDRAW && e.wheel.octet[0]==192);
    input(.digits=true);
    input(.accept=true); // 1
    e.key=11; input(.accept=true);
    assert(e.mode==IP_ROLL && e.wheel.octet[0]==1);
    input(.digits=true);
    tap(704,183); press(R); tap(900,183); press(R);
    tap(1100,183); tap(510,410); tap(706,289);
    assert(!memcmp(e.wheel.octet,(uint8_t[]){1,168,0,1},4));
    input(.back=true);
    assert(!memcmp(e.wheel.octet,(uint8_t[]){1,168,0,1},4));
    input(.digits=true);
    tap(704,183); press(R); tap(900,183); press(R);
    tap(1100,183); tap(510,410); tap(706,289);
    assert(tap(1110,660)==IP_REDRAW && e.mode==IP_ROLL);
    assert(!memcmp(e.wheel.octet,(uint8_t[]){1,2,3,4},4));
    assert(tap(1110,660)==IP_REDRAW && e.mode==IP_CONFIRM);
    assert(tap(1110,660)==IP_CONNECT);
    ip_editor_open(&e,"127.0.0.1",&local,NULL,0);
    assert(input(.accept=true)==IP_REDRAW && e.mode==IP_ROLL);
    assert(input(.accept=true,.back=true)==IP_CANCEL);
    assert(input(.fresh=true,.wheel.now_ms=1)==IP_IDLE);
    input(.fresh=true,.wheel.now_ms=16,.wheel.stick_y=1);
    input(.fresh=true,.wheel.now_ms=36,.wheel.stick_y=1);
    assert(e.wheel.octet[3]==5);
    assert(input(.keyboard=true)==IP_KEYBOARD && e.wheel.offset==0);
    puts("Editor suggestions, stylus capture, keypad, stick, destination and modal checks passed");
}
