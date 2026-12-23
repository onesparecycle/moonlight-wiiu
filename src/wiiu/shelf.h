// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shelf_api.h"
#include "host_key.h"
#include "../storage.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

enum { SHELF_LIMIT=24, SHELF_PINS=12, SHELF_PAGE=6 };
#define SHELF_DIR WARPU_PATH "/runtime"
#define SHELF_BANK_0 SHELF_DIR "/games-0.bin"
#define SHELF_BANK_1 SHELF_DIR "/games-1.bin"

static struct {
    ShelfGame rows[SHELF_LIMIT];
    int count;
    uint32_t revision;
    bool loaded, changed;
} library;

static bool shelf_text(const char *text, size_t cap)
{
    if (!text || !*text || strnlen(text,cap)==cap) return false;
    for (const unsigned char *p=(const unsigned char *)text; *p; ++p)
        if (*p<32 || *p==127) return false;
    return true;
}

static bool shelf_valid(const ShelfGame *game)
{
    return game->id>0 && shelf_text(game->name,sizeof game->name) &&
           shelf_text(game->uuid,sizeof game->uuid) &&
           shelf_text(game->host,sizeof game->host) && config_valid_host(game->host) &&
           (!*game->profile || shelf_text(game->profile,sizeof game->profile)) &&
           (!game->motion || game->is_switch) &&
           (!game->is_switch || (!strncmp(game->name,"Switch - ",9) &&
                                 game->name[9] && game->name[9]!=' '));
}

// Resolve a saved profile by logical name. Never insert an address from the
// runtime file, reuse a Steam profile, or guess between duplicate profiles.
static int shelf_slot(const CONFIGURATION *c,const ShelfGame *g)
{
    int slot=-1;
    for (int i=0;i<c->host_count && i<MAX_HOSTS;++i) {
        const struct host_profile *p=&c->profiles.hosts[i];
        if (!host_same(c->hosts[i],g->host) ||
            (c->profiles.sectioned && p->protocol!=HOST_SUNSHINE) ||
            (*g->profile && (!c->profiles.sectioned || strcasecmp(g->profile,p->id)))) continue;
        if (slot>=0) return -1;
        slot=i;
    }
    return slot;
}

static bool shelf_make(ShelfGame *out,const CONFIGURATION *c,const SERVER_DATA *s,
                       int id,const char *name,bool is_switch,bool motion)
{
    if (!s->paired || !shelf_text(s->uuid,sizeof out->uuid) ||
        !shelf_text(c->address,sizeof out->host) || !shelf_text(name,sizeof out->name) ||
        c->host_index<0 || c->host_index>=MAX_HOSTS) return false;
    *out=(ShelfGame){.id=id,.is_switch=is_switch,.motion=is_switch && motion};
    strcpy(out->name,name);
    strcpy(out->host,c->address);
    strcpy(out->uuid,s->uuid);
    if (c->profiles.sectioned)
        memcpy(out->profile,c->profiles.hosts[c->host_index].id,sizeof out->profile);
    return shelf_valid(out) && shelf_slot(c,out)==c->host_index;
}

static bool shelf_same(const ShelfGame *a,const ShelfGame *b)
{
    return a->id==b->id && host_same(a->host,b->host) &&
           !strcasecmp(a->profile,b->profile) && !strcmp(a->uuid,b->uuid) &&
           !strcmp(a->name,b->name) && a->is_switch==b->is_switch;
}

static int shelf_find(const ShelfGame *g)
{
    for (int i=0;i<library.count;++i)
        if (shelf_same(g,&library.rows[i])) return i;
    return -1;
}

static void shelf_remove(int i)
{
    memmove(library.rows+i,library.rows+i+1,(library.count-i-1)*sizeof(ShelfGame));
    --library.count;
    library.changed=true;
}

// Keep recent order among played titles. Toggling a pin never marks a game
// played, and only the oldest unpinned item can be evicted to make room.
static bool shelf_update(ShelfGame game,bool pin)
{
    int at=shelf_find(&game);
    if (pin && at>=0 && library.rows[at].pinned) {
        if (library.rows[at].played) library.rows[at].pinned=false;
        else shelf_remove(at);
        library.changed=true;
        return true;
    }
    if (pin) {
        int n=0;
        for (int i=0;i<library.count;++i) n+=library.rows[i].pinned;
        if (n>=SHELF_PINS) return false;
        if (at>=0) {
            library.rows[at].pinned=true;
            library.rows[at].motion=game.motion;
            library.changed=true;
            return true;
        }
    }
    game.pinned=pin || (at>=0 && library.rows[at].pinned);
    game.played=!pin;
    if (at>=0) {
        if (at==0 && library.rows[0].played && library.rows[0].motion==game.motion) return true;
        shelf_remove(at);
    }
    if (library.count==SHELF_LIMIT) {
        int oldest=library.count-1;
        while (oldest>=0 && library.rows[oldest].pinned) --oldest;
        if (oldest<0) return false;
        shelf_remove(oldest);
    }
    memmove(library.rows+1,library.rows,library.count*sizeof(ShelfGame));
    library.rows[0]=game;
    ++library.count;
    library.changed=true;
    return true;
}

// All disk fields are byte arrays. Alternate banks so a short write on FAT
// leaves the last good revision readable. No pointers or padding on disk.
typedef struct {
    unsigned char id[4],flags;
    char name[256],host[256],profile[PROFILE_ID_LENGTH],uuid[96];
} ShelfRow;
typedef struct {
    unsigned char magic[4],revision[4],count;
    ShelfRow rows[SHELF_LIMIT];
    unsigned char check[2];
} ShelfFile;

static ShelfFile shelf_file;

static void shelf_pack(unsigned char out[4],uint32_t n)
{
    for (int i=3;i>=0;--i,n>>=8) out[i]=(unsigned char)n;
}

static uint32_t shelf_unpack(const unsigned char in[4])
{
    uint32_t n=0;
    for (int i=0;i<4;++i) n=(n<<8)|in[i];
    return n;
}

static uint16_t shelf_check(void)
{
    const unsigned char *p=(const unsigned char *)&shelf_file;
    unsigned a=0,b=0;
    for (size_t i=0;i<sizeof shelf_file-2;++i) {
        a=(a+p[i])%255;
        b=(b+a)%255;
    }
    return (uint16_t)((b<<8)|a);
}

static bool shelf_read(const char *path,int bank)
{
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    bool ok=fread(&shelf_file,1,sizeof shelf_file,f)==sizeof shelf_file &&
            fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || memcmp(shelf_file.magic,"WGS1",4) ||
        shelf_file.count>SHELF_LIMIT || (int)(shelf_unpack(shelf_file.revision)&1)!=bank ||
        shelf_check()!=(shelf_file.check[0]<<8 | shelf_file.check[1])) return false;
    int pins=0;
    for (int i=0;i<shelf_file.count;++i) {
        ShelfRow *row=&shelf_file.rows[i];
        if ((row->flags&~15) || !(row->flags&3)) return false;
        ShelfGame game={.id=(int)shelf_unpack(row->id),.pinned=row->flags&1,
            .played=row->flags&2,.is_switch=row->flags&4,.motion=row->flags&8};
        memcpy(game.name,row->name,sizeof game.name);
        memcpy(game.host,row->host,sizeof game.host);
        memcpy(game.profile,row->profile,sizeof game.profile);
        memcpy(game.uuid,row->uuid,sizeof game.uuid);
        pins+=game.pinned;
        if (!shelf_valid(&game) || pins>SHELF_PINS) return false;
        for (int j=0;j<i;++j) if (shelf_same(&game,&library.rows[j])) return false;
        library.rows[i]=game;
    }
    library.revision=shelf_unpack(shelf_file.revision);
    library.count=shelf_file.count;
    return true;
}

static void shelf_load(void)
{
    if (library.loaded) return;
    library.loaded=true;
    // Keep only one decoded array in memory. Re-read the first bank if a
    // partially decoded second bank is invalid or older.
    bool first=shelf_read(SHELF_BANK_0,0);
    uint32_t first_revision=library.revision;
    if (shelf_read(SHELF_BANK_1,1) && (!first ||
        (uint32_t)(library.revision-first_revision)<0x80000000u)) return;
    if (first && shelf_read(SHELF_BANK_0,0)) return;
    library.count=0;
    library.revision=0;
}

static bool shelf_store(void)
{
    if (!library.changed) return true;
    memset(&shelf_file,0,sizeof shelf_file);
    memcpy(shelf_file.magic,"WGS1",4);
    uint32_t revision=library.revision+1;
    shelf_pack(shelf_file.revision,revision);
    shelf_file.count=library.count;
    for (int i=0;i<library.count;++i) {
        ShelfGame *g=&library.rows[i];
        ShelfRow *row=&shelf_file.rows[i];
        shelf_pack(row->id,(uint32_t)g->id);
        row->flags=g->pinned | g->played<<1 | g->is_switch<<2 | g->motion<<3;
        strcpy(row->name,g->name);
        strcpy(row->host,g->host);
        strcpy(row->profile,g->profile);
        strcpy(row->uuid,g->uuid);
    }
    uint16_t check=shelf_check();
    shelf_file.check[0]=(unsigned char)(check>>8);
    shelf_file.check[1]=(unsigned char)check;
    mkdir(SHELF_DIR,0700);
    FILE *f=fopen((revision&1) ? SHELF_BANK_1 : SHELF_BANK_0,"wb");
    if (!f) return false;
    bool ok=fwrite(&shelf_file,1,sizeof shelf_file,f)==sizeof shelf_file;
    if (fclose(f) || !ok) return false;
    library.revision=revision;
    library.changed=false;
    return true;
}
