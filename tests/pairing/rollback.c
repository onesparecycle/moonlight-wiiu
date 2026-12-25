// SPDX-License-Identifier: GPL-3.0-or-later
#include "client.h"
#include "priv.h"
#include "uuidstr.h"
bool uuidstr_random(uuidstr_t *id) { *id=(uuidstr_t){0}; return true; }
#include "errors.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static const char *reply;
static int requests;
HTTP_DATA *http_data_alloc(void) {return calloc(1,sizeof(HTTP_DATA));}
void http_data_free(HTTP_DATA *d) { free(d->memory); free(d); }
int http_request(HTTP *http,char *url,HTTP_DATA *data) {
    ++requests;
    assert(!strstr(url,"/unpair"));
    if (!reply) return GS_ERROR;
    data->memory=strdup(reply);
    data->size=strlen(reply);
    return GS_OK;
}
int main(void) {
    struct GS_CLIENT_T client={0};
    SERVER_DATA s={.serverMajorVersion=7};
    s.serverInfo.address="localhost";
    const char *cases[]={NULL,"<bad","<root status_code=\"200\"><paired>0</paired></root>",
        "<root status_code=\"200\"><paired>1</paired></root>"};
    for(unsigned i=0;i<sizeof cases/sizeof *cases;i++){
        requests=0; reply=cases[i];
        assert(gs_pair(&client,&s,"1234")!=GS_OK);
        assert(requests==1 && !s.paired);
    }
    puts("PASS no unpair on initial transport failure, bad XML, rejection or missing cert");
}
