// A simple software font renderer using freetype + gx2, to replace OSScreen
#include "font.h"

#include <stdarg.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

#include <coreinit/memory.h>
#include <whb/gfx.h>
#include <gx2/draw.h>
#include <gx2/registers.h>
#include <gx2/utils.h>
#include <gx2r/surface.h>
#include <gx2r/draw.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "shaders/font_texture.h"

static WHBGfxShaderGroup fontShader = {};
static GX2Texture fontTexture = {};
static GX2Sampler fontSampler = {};
static FT_Library ft_lib = NULL;
static FT_Face ft_face   = NULL;

static uint8_t font_r = 255, font_g = 255, font_b = 255, font_a = 255;

static const float font_vertex_buffer[] __attribute__ ((aligned (GX2_VERTEX_BUFFER_ALIGNMENT))) = {
   -1.0f, -1.0f,  0.0f, 1.0f,
    1.0f, -1.0f,  1.0f, 1.0f,
    1.0f,  1.0f,  1.0f, 0.0f,
   -1.0f,  1.0f,  0.0f, 0.0f,
};

void Font_Init(void)
{
    // Load the system font
    void *font = NULL;
    uint32_t size = 0;
    OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &font, &size);

    if (font && size) {
        FT_Init_FreeType(&ft_lib);
        FT_New_Memory_Face(ft_lib, (FT_Byte *) font, size, 0, &ft_face);
    }

    // Load the shader
    WHBGfxLoadGFDShaderGroup(&fontShader, 0, font_texture_gsh);

    // Initialize the shader attributes
    WHBGfxInitShaderAttribute(&fontShader, "in_pos", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32);
    WHBGfxInitShaderAttribute(&fontShader, "in_texCoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32);
    
    // Initialize the fetch shader
    WHBGfxInitFetchShader(&fontShader);

    // Create a texture to draw the text to
    fontTexture.surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    fontTexture.surface.use = GX2_SURFACE_USE_TEXTURE;
    fontTexture.surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
    fontTexture.surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
    fontTexture.surface.depth = 1;
    fontTexture.surface.width = FONT_BUFFER_WIDTH;
    fontTexture.surface.height = FONT_BUFFER_HEIGHT;
    fontTexture.surface.mipLevels = 1;
    fontTexture.viewNumSlices = 1;
    fontTexture.viewNumMips = 1;
    fontTexture.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);

    GX2RCreateSurface(&fontTexture.surface, GX2R_RESOURCE_BIND_TEXTURE | GX2R_RESOURCE_USAGE_CPU_WRITE | GX2R_RESOURCE_USAGE_GPU_READ);
    GX2InitTextureRegs(&fontTexture);

    // Create a sampler
    GX2InitSampler(&fontSampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);

    // Clear the texture buffer
    Font_Clear();
}

void Font_Deinit(void)
{
    if (ft_face) FT_Done_Face(ft_face);
    if (ft_lib) FT_Done_FreeType(ft_lib);

    WHBGfxFreeShaderGroup(&fontShader);
    GX2RDestroySurfaceEx(&fontTexture.surface, GX2R_RESOURCE_BIND_NONE);
}

void Font_DrawQuad(GX2Texture *texture, const float *vertices)
{
    GX2SetFetchShader(&fontShader.fetchShader);
    GX2SetVertexShader(fontShader.vertexShader);
    GX2SetPixelShader(fontShader.pixelShader);

    GX2SetPixelTexture(texture, 0);
    GX2SetPixelSampler(&fontSampler, 0);

    GX2SetAttribBuffer(0, sizeof(font_vertex_buffer), 4 * sizeof(float), vertices);
    GX2DrawEx(GX2_PRIMITIVE_MODE_QUADS, 4, 0, 1);
}

void Font_Draw(void)
{
    Font_DrawQuad(&fontTexture, font_vertex_buffer);
}

void Font_Draw_TVDRC(void)
{
    WHBGfxBeginRender();

    WHBGfxBeginRenderTV();
    WHBGfxClearColor(GX2_CLEAR_COLOR);
    Font_Draw();
    WHBGfxFinishRenderTV();

    WHBGfxBeginRenderDRC();
    WHBGfxClearColor(GX2_CLEAR_COLOR);
    Font_Draw();
    WHBGfxFinishRenderDRC();

    WHBGfxFinishRender();
}

void Font_Clear(void)
{
    uint8_t* pixels = (uint8_t*) GX2RLockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    memset(pixels, 0, fontTexture.surface.imageSize);
    GX2RUnlockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
}

static void draw_freetype_bitmap(FT_Bitmap *bitmap, FT_Int x, FT_Int y, uint8_t* dst_buffer) {
    FT_Int i, j, p, q;
    FT_Int x_max = x + bitmap->width;
    FT_Int y_max = y + bitmap->rows;

    for (i = x, p = 0; i < x_max; i++, p++) {
        for (j = y, q = 0; j < y_max; j++, q++) {
            if (i < 0 || j < 0 || i >= FONT_BUFFER_WIDTH || j >= FONT_BUFFER_HEIGHT) {
                continue;
            }

            float opacity = bitmap->buffer[q * bitmap->pitch + p] / 255.0f;
            uint32_t offset = (i + j * fontTexture.surface.pitch) * 4;
            dst_buffer[offset    ] = font_r;
            dst_buffer[offset + 1] = font_g;
            dst_buffer[offset + 2] = font_b;
            dst_buffer[offset + 3] = font_a * opacity;
        }
    }
}

void Font_Printw(uint32_t x, uint32_t y, const wchar_t* string)
{
    FT_GlyphSlot slot = ft_face->glyph;
    FT_Vector pen = {(int) x, (int) y};
    uint8_t* pixels = (uint8_t*) GX2RLockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);

    for (; *string; string++) {
        uint32_t charcode = *string;

        if (charcode == '\n') {
            pen.y += ft_face->size->metrics.height >> 6;
            pen.x = x;
            continue;
        }

        FT_Load_Glyph(ft_face, FT_Get_Char_Index(ft_face, charcode), FT_LOAD_DEFAULT);
        FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL);

        draw_freetype_bitmap(&slot->bitmap, pen.x + slot->bitmap_left, pen.y - slot->bitmap_top, pixels);
        pen.x += slot->advance.x >> 6;
    }

    GX2RUnlockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
}

void Font_Print(uint32_t x, uint32_t y, const char* string)
{
    wchar_t *buffer = calloc(strlen(string) + 1, sizeof(wchar_t));

    size_t num = mbstowcs(buffer, string, strlen(string));
    if (num > 0) {
        buffer[num] = 0;
    } 
    else {
        wchar_t* tmp = buffer;
        while ((*tmp++ = *string++));
    }

    Font_Printw(x, y, buffer);
    free(buffer);
}

void Font_Printf(uint32_t x, uint32_t y, const char* msg, ...)
{
    va_list args;
    va_start(args, msg);

    char* tmp = NULL;
    if((vasprintf(&tmp, msg, args) >= 0) && tmp) {
        Font_Print(x, y, tmp);
    }

    va_end(args);
    free(tmp);
}

void Font_SetSize(uint32_t size)
{
    FT_Set_Pixel_Sizes(ft_face, 0, size);
}

static uint8_t *canvas;

void Font_BeginCanvas(void)
{
    canvas = GX2RLockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    if (canvas) memset(canvas, 0, fontTexture.surface.imageSize);
}

void Font_EndCanvas(void)
{
    if (canvas) GX2RUnlockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    canvas = NULL;
}

// Coordinates use a fixed 1280 x 720 canvas on both screens.
void Font_Box(int x, int y, int width, int height, int radius, uint32_t rgb)
{
    if (!canvas || width <= 0 || height <= 0) return;
    if (radius > width / 2) radius = width / 2;
    if (radius > height / 2) radius = height / 2;
    for (int j = 0; j < height; j++) {
        if (j+y < 0 || j+y >= FONT_BUFFER_HEIGHT) continue;
        int inset = 0;
        int edge = j < height / 2 ? j : height - j - 1;
        if (edge < radius) {
            float dy = radius - edge - 0.5f;
            inset = (int)(radius + 0.5f - sqrtf(radius * radius - dy * dy));
        }
        int start = x + inset, end = x + width - inset;
        if (start < 0) start = 0;
        if (end > FONT_BUFFER_WIDTH) end = FONT_BUFFER_WIDTH;
        if (end <= start) continue;
        uint8_t *dst = canvas + 4*((j+y)*fontTexture.surface.pitch + start);
        for (int i = start; i < end; i++, dst += 4) {
            dst[0] = rgb >> 16;
            dst[1] = rgb >> 8;
            dst[2] = rgb;
            dst[3] = 255;
        }
    }
}

static void draw_bitmap(FT_Bitmap *bitmap, int x, int y) {
    for (int row = 0; row < (int)bitmap->rows; row++) {
        if (y + row < 0 || y + row >= FONT_BUFFER_HEIGHT) continue;
        for (int col = 0; col < (int)bitmap->width; col++) {
            if (x + col < 0 || x + col >= FONT_BUFFER_WIDTH) continue;
            unsigned a = bitmap->buffer[row * bitmap->pitch + col] * font_a / 255;
            if (!a) continue;
            uint8_t *dst = canvas + 4*((y+row)*fontTexture.surface.pitch + x+col);
            if (!dst[3]) {
                dst[0] = font_r; dst[1] = font_g; dst[2] = font_b; dst[3] = a;
            } else {
                dst[0] = (font_r*a + dst[0]*(255-a))/255;
                dst[1] = (font_g*a + dst[1]*(255-a))/255;
                dst[2] = (font_b*a + dst[2]*(255-a))/255;
                dst[3] += ((255-dst[3])*a)/255;
            }
        }
    }
}

// Decode host names and application titles independently of the C locale.
static uint32_t read_char(const char **cursor) {
    const unsigned char *p = (const unsigned char *)*cursor;
    unsigned c = *p++;
    *cursor = (const char *)p;
    if (c < 128) return c >= 32 ? c : ' ';
    if (c < 0xc2 || c > 0xf4) return '?';
    int more = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    c &= 0x7f >> (more+1);
    for (int i = 0; i < more; i++) {
        if ((*p & 0xc0) != 0x80) return '?';
        c = (c << 6) | (*p++ & 63);
    }
    *cursor = (const char *)p;
    return c < 32 || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ? '?' : c;
}

void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text)
{
    if (!canvas || !ft_face || !text || FT_Set_Pixel_Sizes(ft_face, 0, size)) return;
    Font_SetColor(rgb >> 16, rgb >> 8, rgb, 255);
    int end = x + width;
    while (*text) {
        uint32_t c = read_char(&text);
        if (FT_Load_Char(ft_face, c, FT_LOAD_RENDER)) continue;
        FT_GlyphSlot slot = ft_face->glyph;
        int advance = slot->advance.x >> 6;
        if (x + advance + (*text ? size : 0) > end) {
            if (!FT_Load_Char(ft_face, 0x2026, FT_LOAD_RENDER) && x + (slot->advance.x >> 6) <= end)
                draw_bitmap(&slot->bitmap, x + slot->bitmap_left, y - slot->bitmap_top);
            break;
        }
        draw_bitmap(&slot->bitmap, x + slot->bitmap_left, y - slot->bitmap_top);
        x += advance;
    }
}

void Font_SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    font_r = r; font_g = g; font_b = b; font_a = a;
}
