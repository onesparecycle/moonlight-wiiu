#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
${CC:-cc} -std=c11 -O1 -g -Wall -Wextra -Werror -fno-sanitize-recover=all \
    -fsanitize=address,undefined -no-pie -Isrc/wiiu tests/bonjour/test.c \
    src/wiiu/mdns.c src/wiiu/ip_hints.c -o "$d/bonjour"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$d/bonjour"
