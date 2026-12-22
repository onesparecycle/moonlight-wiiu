#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
"${CC:-cc}" -std=c11 -pedantic-errors -Wall -Wextra -Werror -Wconversion -Wshadow \
    -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
    -Isrc/wiiu src/wiiu/mdns.c tests/mdns/test.c -o "$d/test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$d/test"
