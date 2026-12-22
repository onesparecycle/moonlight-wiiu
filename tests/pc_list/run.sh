#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
"${CC:-cc}" -std=c11 -pedantic-errors -O1 -g -Wall -Wextra -Wshadow -Wconversion -Werror \
    -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Isrc/wiiu \
    src/wiiu/pc_list.c src/wiiu/mdns.c src/wiiu/ip_hints.c tests/pc_list/test.c -o "$d/pc_list"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$d/pc_list"
