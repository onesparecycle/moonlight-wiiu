#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion \
    -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
    -Isrc/wiiu src/wiiu/ip_wheel.c tests/ip_wheel/test.c -lm -o "$tmp/test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$tmp/test"
