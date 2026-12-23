// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../storage.h"
#include "quick.h"
#include <sys/stat.h>
#include "locale_ru.h"
#include "locale_lab.h"
#include "locale_tune.h"

// Separate from stream profiles. Nothing on the network can set the language.
typedef struct { bool ru, contrast; } UiPrefs;
static UiPrefs ui_prefs;
static bool locale_loaded;
#define UI_STORE WARPU_PATH "/runtime/ui.bin"

static inline const char *tr(const char *text);

static void locale_load(void)
{
    if (locale_loaded) return;
    locale_loaded=true;
    quick_set_lookup(tr);
    ui_prefs=(UiPrefs){0};
    FILE *f=fopen(UI_STORE,"rb");
    if (!f) return;
    unsigned char b[7];
    size_t n=fread(b,1,sizeof b,f);
    bool ok=!ferror(f);
    fclose(f);
    if (!ok || n!=6 || memcmp(b,"WUI1",4) || b[4]>3 || (b[4]^b[5])!=255) return;
    ui_prefs=(UiPrefs){(b[4]&1)!=0,(b[4]&2)!=0};
}

static bool locale_store(void)
{
    quick_set_lookup(tr); // Also invalidate a visible panel in the simulator.
    unsigned char flags=ui_prefs.ru+2*ui_prefs.contrast;
    unsigned char b[6]={'W','U','I','1',flags,(unsigned char)(flags^255)};
    mkdir(WARPU_PATH "/runtime",0700);
    FILE *f=fopen(UI_STORE ".tmp","wb");
    if (!f) return false;
    bool ok=fwrite(b,1,sizeof b,f)==sizeof b;
    if (fclose(f)) ok=false;
    if (ok && rename(UI_STORE ".tmp",UI_STORE)==0) return true;
    remove(UI_STORE ".tmp");
    return false;
}

// Only use with internal UI text, never with host names, titles or addresses.
static inline const char *tr(const char *text)
{
    if (!ui_prefs.ru || !text || !*text) return text;
    size_t lo=0,hi=sizeof(locale_ru)/sizeof(locale_ru[0]);
    while(lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        int cmp=strcmp(text,locale_ru[mid][0]);
        if (!cmp) return locale_ru[mid][1];
        if (cmp>0) lo=mid+1; else hi=mid;
    }
    const char *s=tr_lab(text);
    return s==text ? tr_tune(text) : s;
}
