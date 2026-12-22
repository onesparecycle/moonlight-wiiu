#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -Isrc/wiiu -Ithird_party/moonlight-common-c/src \
  tests/touch/test.c src/wiiu/touch.c -o "$tmp/test"
"$tmp/test"
