#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/vpad"
cat > "$tmp/vpad/input.h" <<'END'
#pragma once
#define VPAD_BUTTON_A     0x8000u
#define VPAD_BUTTON_B     0x4000u
#define VPAD_BUTTON_X     0x2000u
#define VPAD_BUTTON_Y     0x1000u
#define VPAD_BUTTON_LEFT  0x0800u
#define VPAD_BUTTON_RIGHT 0x0400u
#define VPAD_BUTTON_UP    0x0200u
#define VPAD_BUTTON_DOWN  0x0100u
#define VPAD_BUTTON_L     0x0020u
#define VPAD_BUTTON_R     0x0010u
#define VPAD_BUTTON_PLUS  0x0008u
END
${CC:-cc} -std=gnu11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -no-pie \
  -pthread -I"$tmp" -Isrc/wiiu src/wiiu/quick.c tests/quick/test.c -o "$tmp/test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$tmp/test"
