#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir "$d/gx2"
echo 'typedef struct { int unused; } GX2Texture;' > "$d/gx2/texture.h"
cc -std=gnu11 -Wall -Wextra -Werror -I"$d" -Isrc/wiiu -Ithird_party/moonlight-common-c/src tests/link/test.c -o "$d/probe"
"$d/probe"
