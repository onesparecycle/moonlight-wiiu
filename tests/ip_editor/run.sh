#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -Isrc/wiiu -no-pie \
  -fsanitize=address,undefined -fno-sanitize-recover=all tests/ip_editor/test.c \
  src/wiiu/ip_editor.c src/wiiu/ip_wheel.c src/wiiu/ip_hints.c -lm -o "$d/test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$d/test"
