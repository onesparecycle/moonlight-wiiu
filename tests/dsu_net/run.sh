#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
${CC:-cc} -Wall -Wextra -Werror -std=gnu11 ${CFLAGS:-} \
  -Isrc/wiiu -Ithird_party/moonlight-common-c/src \
  tests/dsu_net/test.c src/wiiu/dsu_wire.c -o "$tmp/test"
"$tmp/test"
