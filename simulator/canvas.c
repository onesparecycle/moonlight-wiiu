// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit imports catch any unintended additions to the Wasm host ABI.
#include "font.h"

#define JS(n) __attribute__((import_module("ui"),import_name(#n)))
JS(begin) void js_begin(void);
JS(end) void js_end(void);
JS(label) void js_label(int x,int y,int size,int w,uint32_t color,const char *label);
JS(width) int js_width(int size,const char *label);
JS(fit) size_t js_fit(int size,int width,const char *label);
JS(box) void js_box(int x,int y,int w,int h,int radius,uint32_t color);
JS(image) void js_image(int x,int y,int width,int height,const uint8_t *rgba);
void Font_BeginCanvas(void) { js_begin(); }
void Font_EndCanvas(void) { js_end(); }
void Font_Label(int x,int y,int size,int w,uint32_t color,const char *label) { js_label(x,y,size,w,color,label); }
int Font_TextWidth(int size,const char *label) { return js_width(size,label); }
size_t Font_Fit(int size,int width,const char *label) { return js_fit(size,width,label); }
void Font_Box(int x,int y,int w,int h,int radius,uint32_t color) { js_box(x,y,w,h,radius,color); }
void Font_Image(int x,int y,int w,int h,const uint8_t *rgba) { js_image(x,y,w,h,rgba); }
