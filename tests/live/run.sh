#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
m=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined \
    -fno-sanitize-recover=all -no-pie -DWARPU_LIVE_TEST -I"$m/include" -Isrc/wiiu \
    tests/live/server.c src/wiiu/live.c "$m/library/libmbedcrypto.a" -o "$tmp/live"
python3 -B tests/live/test.py "$tmp/live"
