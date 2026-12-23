// SPDX-License-Identifier: GPL-3.0-or-later
#include "shelf.h"
#include <assert.h>

bool config_valid_host(const char *host) { return !strcmp(host,"desk.local") || !strcmp(host,"den"); }
int main(void)
{
    CONFIGURATION c={.address="desk.local",.host_count=2,.hosts={"desk.local","den"}};
    SERVER_DATA s={.uuid="workstation-a",.paired=true};
    ShelfGame a,b;
    assert(!shelf_make(&a,&c,&s,0,"Desktop",false,false));
    assert(!shelf_make(&a,&c,&s,1,"",false,false));
    assert(!shelf_make(&a,&c,&s,1,"Broken\nTitle",false,false));
    assert(!shelf_make(&a,&c,&s,1,"Hidden",true,false));
    assert(shelf_make(&a,&c,&s,1,"Desktop",false,false));
    assert(shelf_make(&b,&c,&s,2,"Switch - Forest",true,true));
    assert(shelf_slot(&c,&a)==0);
    c.profiles.sectioned=true;
    strcpy(c.profiles.hosts[0].id,"main");
    // Saving a flat or newly added host assigns it a profile ID. An
    // existing unscoped pin may follow only one matching Sunshine host.
    assert(shelf_slot(&c,&a)==0);
    strcpy(c.hosts[1],"desk.local");
    strcpy(c.profiles.hosts[1].id,"other");
    assert(shelf_slot(&c,&a)<0);
    c.profiles.hosts[1].protocol=HOST_STEAM;
    assert(shelf_slot(&c,&a)==0);
    strcpy(c.hosts[1],"den");
    assert(shelf_make(&a,&c,&s,1,"Desktop",false,false));
    assert(shelf_slot(&c,&a)==0);
    strcpy(c.profiles.hosts[0].id,"renamed");
    assert(shelf_slot(&c,&a)<0);
    strcpy(c.profiles.hosts[0].id,"main");
    c.profiles.hosts[0].protocol=HOST_STEAM;
    assert(shelf_slot(&c,&a)<0);
    c.profiles.sectioned=false;
    assert(shelf_make(&a,&c,&s,1,"Desktop",false,false));

    shelf_load();
    assert(!library.count && shelf_update(a,true) && library.rows[0].pinned);
    assert(shelf_store() && library.revision==1);
    assert(shelf_update(b,false) && library.rows[0].played);
    assert(shelf_store() && library.revision==2);
    memset(&library,0,sizeof library);
    shelf_load();
    assert(library.count==2 && library.rows[0].is_switch && library.rows[0].motion);
    // An interrupted second write leaves the previous complete bank readable.
    FILE *f=fopen(SHELF_BANK_0,"wb");
    assert(f && fputs("truncated",f)>=0 && !fclose(f));
    memset(&library,0,sizeof library);
    shelf_load();
    assert(library.count==1 && library.revision==1 && library.rows[0].pinned);
    assert(shelf_update(a,false) && library.count==1 && library.rows[0].pinned);
    assert(shelf_update(a,true) && library.count==1 && !library.rows[0].pinned);
    for (int i=1;i<=SHELF_PINS;++i) {
        a.id=i;
        assert(shelf_update(a,true));
    }
    a.id=100;
    assert(!shelf_update(a,true));
    for (int i=101;i<200;++i) {
        a.id=i;
        assert(shelf_update(a,false));
    }
    assert(library.count==SHELF_LIMIT && library.rows[0].id==199);
    a.id=1;
    assert(shelf_find(&a)>=0);
    b=a; strcpy(b.uuid,"replaced");
    assert(shelf_find(&b)<0);
    b=a; strcpy(b.name,"renamed");
    assert(shelf_find(&b)<0);
    assert(shelf_store());
    memset(&library,0,sizeof library);
    shelf_load();
    assert(library.count==SHELF_LIMIT && library.rows[0].id==199 && shelf_find(&a)>=0);
    puts("PASS shelf identity, pins, bounded recent games and interrupted SD write");
}
