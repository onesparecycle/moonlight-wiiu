// Surface storage has extra row padding to catch assumptions about GX2 pitch.
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "font.h"

enum { PITCH = FONT_BUFFER_WIDTH+16 };
static unsigned char pixels[FONT_BUFFER_HEIGHT][PITCH][4];
static unsigned char *font_data;
static int locks, tv, drc, draws, private_frames, pending_code;
static bool locked, fail_lock;
static void load_font(void **data, uint32_t *size) {
    FILE *f = fopen("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "rb");
    assert(f && !fseek(f, 0, SEEK_END));
    *size = ftell(f);
    rewind(f);
    *data = font_data = malloc(*size);
    assert(*data && fread(*data, 1, *size, f) == *size);
    fclose(f);
}
static void *lock(void) {
    assert(!locked);
    if (fail_lock) return NULL;
    locked = true;
    locks++;
    return pixels;
}
static void unlock(void) {
    assert(locked);
    locked = false;
}

enum {
    VPAD_BUTTON_A=1, VPAD_BUTTON_B=2, VPAD_BUTTON_X=4, VPAD_BUTTON_Y=8,
    VPAD_BUTTON_UP=16, VPAD_BUTTON_DOWN=32, VPAD_BUTTON_LEFT=64, VPAD_BUTTON_RIGHT=128,
    VPAD_BUTTON_L=256, VPAD_BUTTON_R=512, VPAD_BUTTON_MINUS=1024, VPAD_BUTTON_PLUS=2048, VPAD_BUTTON_ZR=4096, VPAD_BUTTON_ZL=8192, VPAD_BUTTON_STICK_R=16384, VPAD_BUTTON_STICK_L=32768
};
typedef struct {
    struct { int pitch,imageSize,dim,use,format,tileMode,depth,width,height,mipLevels; } surface;
    int viewNumSlices,viewNumMips,compMap;
} GX2Texture;
typedef struct {} WHBGfxShaderGroup, GX2Sampler;
#define GX2_VERTEX_BUFFER_ALIGNMENT 16
#define GX2_SURFACE_DIM_TEXTURE_2D 0
#define GX2_SURFACE_USE_TEXTURE 0
#define GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8 0
#define GX2_TILE_MODE_LINEAR_ALIGNED 0
#define GX2_COMP_MAP(...) 0
#define OSGetSharedData(type,i,data,size) load_font(data,size)
#define GX2RCreateSurface(s,flags) ((s)->pitch=PITCH, (s)->imageSize=sizeof pixels)
#define GX2RLockSurfaceEx(...) lock()
#define GX2RUnlockSurfaceEx(...) unlock()
#define GX2RDestroySurfaceEx(...) assert(!locked)
#define GX2InitTextureRegs(...)
#define GX2InitSampler(...)
#define GX2SetFetchShader(...)
#define GX2SetVertexShader(...)
#define GX2SetPixelShader(...)
#define GX2SetPixelTexture(...)
#define GX2SetPixelSampler(...)
#define GX2SetAttribBuffer(...)
#define GX2DrawEx(...) draws++
#define WHBGfxLoadGFDShaderGroup(...)
#define WHBGfxInitShaderAttribute(...)
#define WHBGfxInitFetchShader(...)
#define WHBGfxFreeShaderGroup(...)
#define WHBGfxBeginRender() assert(!locked)
#define WHBGfxBeginRenderTV() tv++
#define WHBGfxClearColor(...)
#define WHBGfxFinishRenderTV() do { if (pending_code) ++private_frames; assert(draws == 2*tv-1-private_frames); } while (0)
#define WHBGfxBeginRenderDRC() drc++
#define WHBGfxFinishRenderDRC()
#define WHBGfxFinishRender() assert(tv == drc && draws == 2*tv-private_frames)

typedef struct { unsigned short x,y; int touched, validity; } VPADTouchData;
#define VPAD_VALID 0
#define VPAD_CHAN_0 0
#define VPAD_TP_1280X720 0
static void VPADGetTPCalibratedPointEx(int chan, int scale, VPADTouchData *point, const VPADTouchData *raw) { (void)chan; (void)scale; *point=*raw; }
