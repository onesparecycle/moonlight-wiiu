#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$(pwd)
mbed=${MBEDTLS_DIR:-"$root/../mbed-host"}
lib="$mbed/library/libmbedcrypto.a"
test -f "$lib"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=c11 -D_DEFAULT_SOURCE -g -O1 -Wall -Wextra -Werror \
  -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -fno-omit-frame-pointer -pthread \
  -Ithird_party/steamlink -Iexperimental/steam -I"$mbed/include" \
  tests/steam/transport.c third_party/steamlink/session.c third_party/steamlink/pb.c \
  third_party/steamlink/util.c third_party/steamlink/sl_mbed.c experimental/steam/bridge.c \
  "$lib" -o "$tmp/transport"
ASAN_OPTIONS=detect_leaks=0 "$tmp/transport"
