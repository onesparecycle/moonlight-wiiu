// MIT. Create a fresh Steam Link identity using Steam's interactive PIN flow.
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include "pairing.h"
#include "profile.h"

int main(int argc, char **argv) {
    if (argc != 2 || !sl_lan_address(argv[1])) {
        fprintf(stderr, "Usage  steam-pair PRIVATE_IPV4_OF_STEAM_PC\n");
        return 2;
    }
    if (!isatty(STDERR_FILENO)) {
        fprintf(stderr, "Run from an interactive terminal so the PIN stays out of log files.\n");
        return 2;
    }
    umask(077);
    signal(SIGPIPE, SIG_IGN);
    char path[40];
    snprintf(path, sizeof path, "steam-%s.bin", argv[1]);
    if (access(path, F_OK) == 0) {
        fprintf(stderr, "A pairing already exists here. Move it somewhere safe before retrying.\n");
        return 2;
    }
    pair_job j = {.device_name = "Wii U GamePad", .config_path = path};
    fprintf(stderr, "Contacting Steam for a new PIN. Enter it only on the intended PC.\n");
    pair_run(&j);
    if (j.phase != PAIR_DONE) {
        fprintf(stderr, "Pairing failed. Check Steam, internet connectivity, certificates and local time.\n");
        return 1;
    }
    fprintf(stderr, "Paired. Keep %s private. Move it to wiiu/apps/moonlight/keys/ on your SD card.\n",path);
    return 0;
}
