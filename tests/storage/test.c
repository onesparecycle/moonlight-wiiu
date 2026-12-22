// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include "storage.h"
#include "conf.h"
#include "errors.h"
#include "priv.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

int disable_gamepad, swap_buttons, autostream;
mouse_modes mouse_mode;
void LiInitializeStreamConfiguration(PSTREAM_CONFIGURATION s) { memset(s, 0, sizeof *s); }

int main(int argc, char **argv) {
    assert(argc >= 2);
    if (!strcmp(argv[1], "generate")) {
        assert(argc == 3 && gs_conf_init(argv[2]) == GS_OK);
        return 0;
    }
    CONFIGURATION c;
    config_parse(0, NULL, &c);
    if (!strcmp(argv[1], "blocked")) {
        assert(!c.key_dir[0] && c.warnings && !autostream);
    } else {
        assert(!strcmp(c.key_dir, WARPU_KEYS));
        if (!strcmp(argv[1], "defaults")) assert(!c.address);
        else assert(c.address && !strcmp(c.address, argv[1]));
        if (argc > 2 && !strcmp(argv[2], "backup")) {
            assert(c.warnings && !autostream);
        } else {
            assert(!c.warnings);
        }
        if (argc > 2 && !strcmp(argv[2], "paired")) {
            struct GS_CLIENT_T client = {0};
            assert(gs_conf_load(&client, c.key_dir) == GS_OK);
            mbedtls_pk_free(&client.pk);
            mbedtls_x509_crt_free(&client.cert);
        }
    }
    free(c.address);
    free(c.app);
    return 0;
}
