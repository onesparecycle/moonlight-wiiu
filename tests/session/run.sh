#!/bin/bash
# Linux C11 host. Use production config, menu, main loop and listener callbacks.
# Controller, Bonjour and host calls are test doubles. No hardware or real network.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp"/{gx2,whb,vpad,mbedtls,SDL2}
echo 'typedef struct { int unused; } GX2Texture;' > "$tmp/gx2/texture.h"
echo 'int WHBGfxInit(void); void WHBGfxShutdown(void);' > "$tmp/whb/gfx.h"
cat > "$tmp/SDL2/SDL.h" <<'END'
#define SDL_INIT_AUDIO 16
int SDL_InitSubSystem(unsigned);
void SDL_QuitSubSystem(unsigned);
END
cat > "$tmp/mbedtls/entropy.h" <<'END'
#include <stddef.h>
typedef struct { int unused; } mbedtls_entropy_context;
void mbedtls_entropy_init(mbedtls_entropy_context *);
void mbedtls_entropy_free(mbedtls_entropy_context *);
int mbedtls_entropy_func(void *, unsigned char *, size_t);
END
grep -o 'VPAD_BUTTON_[A-Z_]*' src/wiiu/menu.c | sort -u |
  awk '{print "#define "$1" (1u<<"NR")"}' > "$tmp/vpad/input.h"
flags=(-std=gnu11 -g -O1 -Wall -Wextra -Werror -Wno-unused-parameter
       -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
       -no-pie -pthread -D__WIIU__ '-DMOONLIGHT_WIIU_PATH="."'
       -I"$tmp" -Isrc -Ilibgamestream -Ithird_party/moonlight-common-c/src)
"${CC:-cc}" "${flags[@]}" -Dmain=moonlight_main -c src/main.c -o "$tmp/main.o"
"${CC:-cc}" "${flags[@]}" tests/session/session.c src/{storage,config}.c \
  src/wiiu/{menu,mdns,pc_list,pair_history}.c src/wiiu/ip_{editor,view,wheel,hints}.c \
  src/_connection.c "$tmp/main.o" -lm -o "$tmp/session"
cd "$tmp"
# Some Linux sandboxes forbid LeakSanitizer's ptrace. Enable with ASAN_OPTIONS=detect_leaks=1.
ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}" ./session
