#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
m=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=gnu11 -ffunction-sections -fdata-sections -Wl,--gc-sections -DUSE_MBEDTLS \
   -Ilibgamestream -Ithird_party/moonlight-common-c/src -Ithird_party/uuidstr -I"$m/include" \
   tests/pairing/rollback.c libgamestream/{client,xml,set_error}.c third_party/uuidstr/uuidstr.c \
   "$m"/library/lib{mbedx509,mbedcrypto}.a -lexpat -o "$tmp/check"
"$tmp/check"
