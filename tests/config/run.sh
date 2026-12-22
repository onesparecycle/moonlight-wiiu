#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
repo=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
${CC:-cc} -Wall -Wextra -Werror -std=gnu11 -Isrc -Ithird_party/moonlight-common-c/src \
  '-DMOONLIGHT_WIIU_PATH="sd"' src/config.c src/storage.c tests/config/test.c -o "$tmp/test"
cd "$tmp"
./test "$repo/warpu.conf"
