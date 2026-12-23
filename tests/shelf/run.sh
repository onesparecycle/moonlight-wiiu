#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
${CC:-cc} -std=gnu11 -Wall -Wextra -Werror -g -O1 -no-pie \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -Isrc/wiiu -Ilibgamestream -Ithird_party/moonlight-common-c/src \
    '-DWARPU_PATH="card"' tests/shelf/test.c -o "$d/test"
cd "$d"
mkdir card
./test
