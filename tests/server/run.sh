#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
repo=$PWD
${CC:-cc} -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined \
    -fno-sanitize-recover=all -no-pie -Isrc -Ithird_party/moonlight-common-c/src \
    '-DWARPU_PATH="sd"' src/config.c src/storage.c tests/server/profiles.c -o "$d/profiles"
(cd "$d" && ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}" ./profiles \
    "$repo/server/client/warpu-wired.conf" "$repo/server/client/warpu-switch.conf")
python3 tests/server/test.py
