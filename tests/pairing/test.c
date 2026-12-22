// SPDX-License-Identifier: GPL-3.0-or-later
#include "conf.h"
#include "priv.h"
#include "errors.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_test_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f && fputs(data, f) >= 0 && !fclose(f));
}

int main(void) {
    struct GS_CLIENT_T client = {0};
    assert(mkdir("keys",0700) == 0);
    write_test_file("keys/steam-test.bin","synthetic");
    assert(gs_conf_load(&client,"keys") == GS_BAD_CONF);
    assert(gs_conf_init("keys") == GS_OK);
    assert(gs_conf_load(&client,"keys") == GS_OK);
    mbedtls_pk_free(&client.pk);
    mbedtls_x509_crt_free(&client.cert);
    assert(gs_conf_init("keys") == GS_BAD_PAIRING_FILES);
    FILE *f = fopen("keys/client.pem","ab");
    assert(f);
    for (int i=0;i<4200;i++) assert(fputc('\n',f) != EOF);
    assert(!fclose(f));
    assert(gs_conf_load(&client,"keys") == GS_BAD_PAIRING_FILES);
    write_test_file("keys/client.pem","bad");
    assert(gs_conf_load(&client,"keys") == GS_BAD_PAIRING_FILES);
    assert(!unlink("keys/uniqueid.dat"));
    assert(gs_conf_init("keys") == GS_BAD_PAIRING_FILES);
    char check[10] = {0};
    f = fopen("keys/steam-test.bin","rb");
    assert(f && fread(check,1,9,f)==9 && !strcmp(check,"synthetic") && !fclose(f));
    puts("PASS Steam-only directory, fresh pairing, oversized, malformed and partial pairing files");
}
