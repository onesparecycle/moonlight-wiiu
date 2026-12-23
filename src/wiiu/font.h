#pragma once

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdint.h>
#include <stdio.h>

#define GX2_CLEAR_COLOR 0.043f, 0.063f, 0.106f, 1.0f

#define FONT_BUFFER_WIDTH 1280
#define FONT_BUFFER_HEIGHT 720

void Font_Init(void);

void Font_Deinit(void);

void Font_Draw(void);

void Font_Draw_TVDRC(void);
void Font_Draw_DRConly(void);

void Font_Clear(void);

void Font_SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

// Batch an entire menu into one CPU surface write and one cache flush.
void Font_BeginCanvas(void);
void Font_EndCanvas(void);
void Font_Image(int x, int y, int width, int height, const uint8_t *rgba);
void Font_Box(int x, int y, int width, int height, int radius, uint32_t rgb);
// Optional label style bit. A backend can ignore this above the RGB bytes.
#define FONT_LABEL_OUTLINE 0x01000000u
// Pixel advance and UTF-8 bytes that fit, measured with the same face as Font_Label.
int Font_TextWidth(int size, const char *text);
size_t Font_Fit(int size, int width, const char *text);
void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text);
