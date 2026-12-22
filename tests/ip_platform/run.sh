#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Reuse the production poll without linking any of the stream input worker.
sed -n '/^uint32_t wiiu_input_buttons_triggered(void)$/,/^}$/p' src/wiiu/input.c > "$tmp/poll.inc"
"${CC:-cc}" -std=c11 -O1 -g -Wall -Wextra -Werror -no-pie \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -I"$tmp" -Itests/ip_platform -Isrc/wiiu tests/ip_platform/test.c \
    src/wiiu/ip_platform.c src/wiiu/ip_hints.c src/wiiu/menu_touch.c src/wiiu/ip_wheel.c \
    -lm -o "$tmp/test"
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$tmp/test"
