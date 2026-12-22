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

void Font_Clear(void);

void Font_Printw(uint32_t x, uint32_t y, const wchar_t* string);

void Font_Print(uint32_t x, uint32_t y, const char* string);

void Font_Printf(uint32_t x, uint32_t y, const char* msg, ...);

void Font_SetSize(uint32_t size);

void Font_SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

// Batch an entire menu into one CPU surface write and one cache flush.
void Font_BeginCanvas(void);
void Font_EndCanvas(void);
void Font_Box(int x, int y, int width, int height, int radius, uint32_t rgb);
void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text);
