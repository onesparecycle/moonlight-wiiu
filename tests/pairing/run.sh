#!/bin/sh
set -eu
umask 077
cd "$(dirname "$0")/../.."
m=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  -Ilibgamestream -Ithird_party/moonlight-common-c/src -I"$m/include" \
  tests/pairing/test.c libgamestream/conf.c libgamestream/set_error.c libgamestream/mkcert.c \
  "$m/library/libmbedx509.a" "$m/library/libmbedcrypto.a" -o "$tmp/test"
cd "$tmp"
./test
