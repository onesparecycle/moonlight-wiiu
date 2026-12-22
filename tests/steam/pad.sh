#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror \
  -Itests/dsu_pad -Ithird_party/steamlink -Isrc/wiiu \
  tests/steam/pad.c -lm -o "$tmp/pad"
"$tmp/pad" "$tmp/profile"
