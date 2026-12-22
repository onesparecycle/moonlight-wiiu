// SPDX-License-Identifier: GPL-3.0-or-later
#include "artwork.h"
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MOONLIGHT_WIIU_PATH
#define MOONLIGHT_WIIU_PATH "/vol/external01/wiiu/apps/moonlight"
#endif
#define MAX_SOURCE_DIM 1024
#define PAGE_SIZE 6
static uint8_t tiles[PAGE_SIZE][ARTWORK_SIZE * ARTWORK_SIZE * 4];
static bool present[PAGE_SIZE];

void artwork_clear(void) { memset(present, 0, sizeof present); }
const uint8_t *artwork_get(int slot) {
    return slot >= 0 && slot < PAGE_SIZE && present[slot] ? tiles[slot] : NULL;
}

static void load(int slot, int id)
{
    if (id <= 0) return;
    char path[sizeof(MOONLIGHT_WIIU_PATH) + 40];
    snprintf(path, sizeof path, MOONLIGHT_WIIU_PATH "/artwork/%d.png", id);
    png_image image = {0};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path)) { png_image_free(&image); return; }
    if (!image.width || !image.height || image.width > MAX_SOURCE_DIM || image.height > MAX_SOURCE_DIM) {
        png_image_free(&image); return;
    }
    image.format = PNG_FORMAT_RGBA;
    size_t bytes = (size_t)image.width * image.height * 4;
    uint8_t *source = malloc(bytes);
    if (!source) { png_image_free(&image); return; }
    if (png_image_finish_read(&image, NULL, source, 0, NULL)) {
        for (int y=0; y<ARTWORK_SIZE; ++y) for (int x=0; x<ARTWORK_SIZE; ++x) {
            unsigned sx=(unsigned)x*image.width/ARTWORK_SIZE, sy=(unsigned)y*image.height/ARTWORK_SIZE;
            memcpy(&tiles[slot][(y*ARTWORK_SIZE+x)*4], &source[(sy*image.width+sx)*4], 4);
        }
        present[slot] = true;
    }
    free(source);
    png_image_free(&image);
}

void artwork_load_page(PAPP_LIST apps, int first)
{
    artwork_clear();
    while (apps && first-- > 0) apps=apps->next;
    for (int i=0; apps && i<PAGE_SIZE; ++i, apps=apps->next) load(i, apps->id);
}
