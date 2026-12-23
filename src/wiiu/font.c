// A simple software font renderer using freetype + gx2, to replace OSScreen
#include "font.h"

#include <stdbool.h>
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
#include "locale_font.h"
static FT_Face ft_fallback;
static FT_Library ft_lib = NULL;
static FT_Face ft_face   = NULL;
// ASCII dominates wheel readouts and static legends. Cache advances only,
// never FreeType's mutable glyph slots. Zero means no entry.
static uint16_t advances[80][96];

static uint8_t font_r = 255, font_g = 255, font_b = 255, font_a = 255;

static const float font_vertex_buffer[] __attribute__ ((aligned (GX2_VERTEX_BUFFER_ALIGNMENT))) = {
   -1.0f, -1.0f,  0.0f, 1.0f,
    1.0f, -1.0f,  1.0f, 1.0f,
    1.0f,  1.0f,  1.0f, 0.0f,
   -1.0f,  1.0f,  0.0f, 0.0f,
};

void Font_Init(void)
{
    memset(advances,0,sizeof advances);
    // Load the system font
    void *font = NULL;
    uint32_t size = 0;
    OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &font, &size);

    if (!FT_Init_FreeType(&ft_lib)) {
        if (font && size)
            FT_New_Memory_Face(ft_lib, (FT_Byte *) font, size, 0, &ft_face);
        if (!ft_face || !FT_Get_Char_Index(ft_face,0x0410) || !FT_Get_Char_Index(ft_face,0x0451)) {
            FT_New_Memory_Face(ft_lib,fallback_sans,sizeof fallback_sans,0,&ft_fallback);
            if (!ft_face) { ft_face=ft_fallback; ft_fallback=NULL; }
        }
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
    if (ft_fallback) FT_Done_Face(ft_fallback);
    if (ft_face) FT_Done_Face(ft_face);
    if (ft_lib) FT_Done_FreeType(ft_lib);
    ft_lib=NULL; ft_face=NULL; ft_fallback=NULL;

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

// Failed locks must never redisplay a previous private GamePad surface.
static int canvas_ready;
void Font_Draw(void)
{
    if (canvas_ready) Font_DrawQuad(&fontTexture, font_vertex_buffer);
}

static void draw_displays(int show_tv)
{
    WHBGfxBeginRender();

    WHBGfxBeginRenderTV();
    WHBGfxClearColor(GX2_CLEAR_COLOR);
    if (show_tv) Font_Draw();
    WHBGfxFinishRenderTV();

    WHBGfxBeginRenderDRC();
    WHBGfxClearColor(GX2_CLEAR_COLOR);
    Font_Draw();
    WHBGfxFinishRenderDRC();

    WHBGfxFinishRender();
}

void Font_Draw_TVDRC(void) { draw_displays(1); }
void Font_Draw_DRConly(void) { draw_displays(0); }

void Font_Clear(void)
{
    canvas_ready=0;
    uint8_t* pixels = (uint8_t*) GX2RLockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    if (!pixels) return;
    memset(pixels, 0, fontTexture.surface.imageSize);
    GX2RUnlockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
}

static uint8_t *canvas;

void Font_BeginCanvas(void)
{
    canvas_ready=0;
    canvas = GX2RLockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    if (canvas) memset(canvas, 0, fontTexture.surface.imageSize);
}

void Font_EndCanvas(void)
{
    if (canvas) GX2RUnlockSurfaceEx(&fontTexture.surface, 0, GX2R_RESOURCE_BIND_NONE);
    canvas_ready=canvas!=NULL;
    canvas = NULL;
}

// Coordinates use a fixed 1280 x 720 canvas on both screens.
void Font_Box(int x, int y, int width, int height, int radius, uint32_t rgb)
{
    if (!canvas || width <= 0 || height <= 0) return;
    const uint8_t rgba[] = {(uint8_t)(rgb>>16),(uint8_t)(rgb>>8),(uint8_t)rgb,255};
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
        // Preserve RGBA byte order on both host and PowerPC.
        for (int i=start; i<end; ++i,dst+=4) memcpy(dst,rgba,sizeof rgba);
    }
}

// Blend tightly packed RGBA cover pixels into the active canvas.
void Font_Image(int x, int y, int width, int height, const uint8_t *rgba)
{
    if (!canvas || !rgba || width <= 0 || height <= 0) return;
    for (int row=0; row<height; ++row) for (int col=0; col<width; ++col) {
        if (x+col < 0 || x+col >= FONT_BUFFER_WIDTH || y+row < 0 || y+row >= FONT_BUFFER_HEIGHT) continue;
        const uint8_t *src=rgba+4*((size_t)row*width+col);
        uint8_t *dst=canvas+4*((y+row)*fontTexture.surface.pitch+x+col);
        unsigned a=src[3];
        for (int k=0; k<3; ++k) dst[k]=(src[k]*a+dst[k]*(255-a))/255;
        dst[3] += ((255-dst[3])*a)/255;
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

static FT_Face glyph_face(uint32_t c)
{
    return ft_fallback && c>=128 && !FT_Get_Char_Index(ft_face,c) ? ft_fallback : ft_face;
}

// Use advances for both measurement and drawing. In particular, reserve an
// ellipsis only when the complete string actually overflows.
static int measure(int size, int width, const char *text, size_t *bytes)
{
    if (bytes) *bytes = 0;
    if (!ft_face || !text || size <= 0 || width <= 0 ||
        FT_Set_Pixel_Sizes(ft_face, 0, size)) return 0;
    if (ft_fallback) FT_Set_Pixel_Sizes(ft_fallback,0,size);
    int used = 0;
    const char *start = text;
    while (*text) {
        uint32_t c = read_char(&text);
        FT_Face face=glyph_face(c);
        uint16_t *cached = size<80 && c>=32 && c<128 ? &advances[size][c-32] : NULL;
        int advance=0;
        if (cached && *cached) advance=*cached;
        else if (!FT_Load_Char(face,c,FT_LOAD_DEFAULT)) {
            advance=face->glyph->advance.x >> 6;
            if (cached && advance>0 && advance<=UINT16_MAX) *cached=(uint16_t)advance;
        }
        if (advance > width-used) break;
        used += advance;
        if (bytes) *bytes = text - start;
    }
    return used;
}

int Font_TextWidth(int size, const char *text)
{
    return measure(size, INT32_MAX, text, NULL);
}

size_t Font_Fit(int size, int width, const char *text)
{
    size_t bytes;
    measure(size, width, text, &bytes);
    return bytes;
}

void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text)
{
    if (!canvas || !ft_face || !text || size <= 0 || width <= 0) return;
    size_t bytes = Font_Fit(size, width, text);
    bool shortened = text[bytes] != 0;
    if (shortened) {
        int ellipsis = Font_TextWidth(size, "\xe2\x80\xa6");
        if (ellipsis > width) return;
        bytes = Font_Fit(size, width - ellipsis, text);
    }
    Font_SetColor(rgb >> 16, rgb >> 8, rgb, 255);
    const char *end = text + bytes;
    while (text < end || shortened) {
        uint32_t c;
        if (text < end) c = read_char(&text);
        else { c = 0x2026; shortened = false; }
        FT_Face face=glyph_face(c);
        if (FT_Load_Char(face, c, FT_LOAD_RENDER)) continue;
        FT_GlyphSlot slot = face->glyph;
        int left=x+slot->bitmap_left, top=y-slot->bitmap_top;
        if (rgb & FONT_LABEL_OUTLINE) {
            Font_SetColor(255,255,255,216);
            for (int j=-2; j<=2; j+=2)
                for (int i=-2; i<=2; i+=2)
                    if (i || j) draw_bitmap(&slot->bitmap,left+i,top+j);
            Font_SetColor(rgb>>16,rgb>>8,rgb,255);
        }
        draw_bitmap(&slot->bitmap,left,top);
        x += slot->advance.x >> 6;
    }
}

void Font_SetColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    font_r = r; font_g = g; font_b = b; font_a = a;
}
