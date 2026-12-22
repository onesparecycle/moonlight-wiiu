#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir -p "$tmp/include/SDL2" "$tmp/include/gx2" "$tmp/include/h264" "$tmp/profile"
cat > "$tmp/include/SDL2/SDL_thread.h" <<'HEADER'
typedef struct SDL_Thread SDL_Thread;
SDL_Thread *SDL_CreateThreadWithStackSize(int (*fn)(void *), const char *name, unsigned stack, void *arg);
void SDL_WaitThread(SDL_Thread *thread, int *status);
HEADER
cat > "$tmp/include/SDL2/SDL_timer.h" <<'HEADER'
void SDL_Delay(unsigned ms);
HEADER
cat > "$tmp/include/gx2/texture.h" <<'HEADER'
typedef struct { int unused; } GX2Texture;
HEADER
cat > "$tmp/include/h264/stream.h" <<'HEADER'
#include <stdint.h>
#include <stddef.h>
int H264DECGetImageSize(const uint8_t *, size_t, int, int32_t *, int32_t *);
HEADER
"${CC:-cc}" -std=c11 -D_DEFAULT_SOURCE -g -O1 -Wall -Wextra -Werror \
  -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -fno-omit-frame-pointer -pthread \
  -I"$tmp/include" -Itests/dsu_pad -Ithird_party/moonlight-common-c/src \
  -Ithird_party/steamlink -Iexperimental/steam -Isrc/wiiu \
  tests/steam/lifecycle.c src/wiiu/steam.c experimental/steam/bridge.c \
  third_party/steamlink/util.c -o "$tmp/lifecycle"
ASAN_OPTIONS=detect_leaks=0 "$tmp/lifecycle" "$tmp/profile"
