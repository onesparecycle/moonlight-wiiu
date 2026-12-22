#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
m=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rename=()
for f in random symmetric_encrypt symmetric_decrypt encrypt_control decrypt_control decrypt_zero_iv auth_token; do
    rename+=("-Dsl_$f=desktop_$f")
done
flags=(-Ithird_party/steamlink -g -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all)
cc "${flags[@]}" "${rename[@]}" -c tools/steam-pair/slcrypto.c -o "$tmp/desktop.o"
cc "${flags[@]}" -I"$m/include" tests/steam/interop.c third_party/steamlink/sl_mbed.c \
   "$tmp/desktop.o" -lcrypto "$m/library/libmbedcrypto.a" -o "$tmp/test"
"$tmp/test"
