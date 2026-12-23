#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
for h in coreinit/cache.h coreinit/thread.h coreinit/time.h sndcore2/core.h sndcore2/voice.h \
         SDL2/SDL.h SDL2/SDL_audio.h opus/opus_multistream.h gx2/texture.h; do
    mkdir -p "$d/$(dirname "$h")"
    touch "$d/$h"
done
${CC:-cc} -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -pthread \
  ${CFLAGS:--O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie} \
  -I"$d" -Isrc/wiiu -Ithird_party/moonlight-common-c/src tests/ax/test.c -o "$d/ax-test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} timeout 15 "$d/ax-test"
