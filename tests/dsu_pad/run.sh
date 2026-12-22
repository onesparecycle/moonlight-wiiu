#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -Itests/dsu_pad -Isrc/wiiu \
  tests/dsu_pad/test.c src/wiiu/dsu_pad.c src/wiiu/dsu_wire.c -lm -o "$tmp/test"
"$tmp/test"
