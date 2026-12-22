// SPDX-License-Identifier: GPL-3.0-or-later
// Compile the real FreeType rasterizer against an in-memory GX2 surface.
#include "host.h"
#include "font.c"

void capture(const char *file)
{
    assert(!locked && Font_TextWidth(24, "Host") > 0);
    Font_Draw_TVDRC();
    FILE *f = fopen(file, "wb");
    assert(f);
    fprintf(f, "P6\n%d %d\n255\n", FONT_BUFFER_WIDTH, FONT_BUFFER_HEIGHT);
    for (int y = 0; y < FONT_BUFFER_HEIGHT; ++y) {
        uint8_t row[FONT_BUFFER_WIDTH][3];
        for (int x = 0; x < FONT_BUFFER_WIDTH; ++x)
            memcpy(row[x], pixels[y][x], 3);
        for (int x = FONT_BUFFER_WIDTH; x < PITCH; ++x)
            assert(!pixels[y][x][3]);  // Row padding is outside the canvas.
        assert(fwrite(row, 1, sizeof row, f) == sizeof row);
    }
    assert(!fclose(f));
}
