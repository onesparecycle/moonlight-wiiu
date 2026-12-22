// SPDX-License-Identifier: GPL-3.0-or-later
#include "system_ui.h"
#include <assert.h>
#include <string.h>

// Record draw commands. No SDK, font files, rendering context or controller.
static struct box { UiRect r; int radius; uint32_t color; } boxes[1024];
static struct label { int x, y, size, w; uint32_t color; const char *text; } labels[4];
static int nbox, nlabel;
static bool open;

void Font_BeginCanvas(void)
{
    assert(!open);
    open = true;
    nbox = nlabel = 0;
}

void Font_EndCanvas(void)
{
    assert(open);
    open = false;
}

void Font_Box(int x, int y, int w, int h, int radius, uint32_t rgb)
{
    assert(open && nbox < (int)(sizeof boxes / sizeof *boxes));
    assert(w > 0 && h > 0 && x >= 0 && x + w <= FONT_BUFFER_WIDTH);
    assert(y >= 0 && y + h <= FONT_BUFFER_HEIGHT && rgb <= 0xffffff);
    boxes[nbox++] = (struct box){{x,y,w,h}, radius, rgb};
}

int Font_TextWidth(int size, const char *text)
{
    return (int)strlen(text) * size / 2;
}

void Font_Label(int x, int y, int size, int width, uint32_t rgb, const char *text)
{
    assert(open && nlabel < (int)(sizeof labels / sizeof *labels));
    assert(size > 0 && width > 0 && x >= 0 && x + width <= FONT_BUFFER_WIDTH);
    assert(y >= 0 && y < FONT_BUFFER_HEIGHT);
    labels[nlabel++] = (struct label){x,y,size,width,rgb,text};
}

static void hit_bounds(void)
{
    UiRect r = ui_rect(100, 40, 35, 29);
    for (int y = 39; y <= 73; ++y)
        for (int x = 99; x <= 135; ++x)
            assert(ui_hit(r,x,y) == (x >= 100 && x <= 134 && y >= 40 && y <= 68));
    assert(!ui_hit(r,135,40) && ui_hit(ui_rect(135,40,35,29),135,40));
    assert(ui_hit(ui_rect(1279,719,1,1),1279,719));
    assert(!ui_hit(ui_rect(0,0,0,2),0,0));
    assert(!ui_hit(ui_inset(ui_rect(0,0,10,10),5),5,5));
    UiRect inner = ui_inset(r,3);
    assert(inner.x == 103 && inner.y == 43 && inner.w == 29 && inner.h == 23);
}

static void gradients(void)
{
    // Independent single-channel formula catches any carry between channels.
    const unsigned a = 0xFE0188, b = 0x03FFDD;
    for (unsigned t = 0; t <= 256; ++t) {
        unsigned rgb = ui_mix(a,b,t);
        for (unsigned shift = 0; shift <= 16; shift += 8) {
            unsigned x = (a >> shift) & 255, y = (b >> shift) & 255;
            assert(((rgb >> shift) & 255) == (x*(256-t) + y*t) / 256);
        }
    }
    Font_BeginCanvas();
    ui_gradient(ui_rect(0,0,0,1),0,a,b);
    ui_gradient(ui_rect(0,0,1,-1),0,a,b);
    assert(!nbox);
    ui_gradient(ui_rect(1279,719,1,1),999,a,b);
    assert(nbox == 1 && boxes[0].color == a);
    Font_EndCanvas();
    // Exactly one scanline per row for both odd and even heights. Oversized
    // corner radii must be limited by both the height and the width.
    for (int h = 2; h <= 36; ++h) {
        Font_BeginCanvas();
        ui_gradient(ui_rect(10,20,20,h),999,a,b);
        assert(nbox == h && boxes[0].color == a && boxes[1].color == b);
        int width[36] = {0};
        for (int i = 0; i < nbox; ++i) {
            UiRect r = boxes[i].r;
            int row = r.y-20;
            assert(row >= 0 && row < h && !width[row]);
            assert(r.h == 1 && boxes[i].radius == 0 && r.x >= 10 && 2*r.x+r.w == 40);
            width[row] = r.w;
        }
        for (int j = 0; j < h/2; ++j) {
            assert(width[j] == width[h-j-1] && width[j] <= width[j+1]);
        }
        assert(width[h/2] == 20);
        Font_EndCanvas();
    }
}

static void buttons(void)
{
    UiRect face = ui_rect(60,200,160,50);
    const UiFace states[] = {UI_NORMAL, UI_SELECTED, UI_DISABLED, UI_INSET};
    for (int i = 0; i < 4; ++i) {
        Font_BeginCanvas();
        UiFace style = states[i];
        ui_button(face, style, 20, "Next");
        assert(nlabel == 1 && !strcmp(labels[0].text,"Next"));
        assert(labels[0].x == 120 && labels[0].y == 232 && labels[0].w == 94);
        assert(labels[0].color == (style == UI_SELECTED ? UI_ACCENT : UI_INK));
        bool rim = false;
        int bottom = 0;
        for (int j = 0; j < nbox; ++j) {
            UiRect r = boxes[j].r;
            assert(r.x >= face.x && r.x+r.w <= face.x+face.w && r.y >= face.y);
            if (r.y+r.h > bottom) bottom = r.y+r.h;
            if (boxes[j].color == 0x0C9999) rim = true;
        }
        assert(rim == (style == UI_SELECTED));
        assert(bottom == (style == UI_DISABLED || style == UI_INSET ? 250 : 254));
        assert(!ui_hit(face,100,250)); // A shadow cannot activate a button.
        Font_EndCanvas();
    }
    Font_BeginCanvas();
    ui_button(ui_rect(10,10,52,48),UI_NORMAL,20,"Next");
    ui_button(ui_rect(10,64,51,48),UI_NORMAL,20,"Next");
    assert(labels[0].x == 16 && labels[0].w == 40);
    assert(labels[1].x == 16 && labels[1].w == 39); // Renderer must clip.
    Font_EndCanvas();
}

static void actions(void)
{
    Font_BeginCanvas();
    // Short keys get the minimum badge width, long keys expand it.
    ui_action(ui_rect(40,100,92,50),UI_SELECTED,20,"A","Play");
    ui_action(ui_rect(40,160,106,50),UI_NORMAL,20,"L/R","Host");
    assert(nlabel == 4);
    for (int i = 0; i <= 2; i += 2) {
        assert(labels[i].color == UI_WHITE);
        assert(labels[i+1].x == (i ? 100 : 86));
        assert(labels[i+1].w == Font_TextWidth(20,labels[i+1].text));
        assert(labels[i+1].color == (i ? UI_INK : UI_ACCENT));
    }
    Font_EndCanvas();
}

static void screen(void)
{
    ui_screen("Network");
    assert(open && nlabel == 1 && labels[0].size == 41);
    assert(boxes[0].r.w == 1280 && boxes[0].r.y == 0);
    bool rows[720] = {false};
    for (int i = 0; i < nbox; ++i) {
        UiRect r = boxes[i].r;
        if (r.w == 1280)
            for (int y = r.y; y < r.y+r.h; ++y) rows[y] = true;
    }
    for (int y = 0; y < 720; ++y) assert(rows[y]);
    int first = nbox;
    ui_chevron(640,360,0,-1,UI_ACCENT);
    ui_chevron(640,360,1,0,UI_ACCENT);
    assert(nbox == first + 46);
    Font_EndCanvas();

    ui_screen("An extremely long heading which is too wide for the available title area");
    assert(nlabel == 1 && labels[0].w == 1040 && labels[0].x == 155);
    Font_EndCanvas();
}

int main(void)
{
    hit_bounds();
    gradients();
    buttons();
    actions();
    screen();
    assert(!open);
    puts("System UI controls and geometry passed");
    return 0;
}
