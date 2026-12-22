#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" = Darwin ] && command -v brew >/dev/null; then
    prefix=$(brew --prefix openssl@3)
    export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
fi
p=../../third_party/steamlink
cc -std=gnu11 -O2 -Wall -Wextra -I"$p" $(pkg-config --cflags openssl) \
    main.c tls.c pairing.c slcrypto.c "$p/pb.c" "$p/util.c" "$p/discovery.c" \
    -o steam-pair $(pkg-config --libs openssl)
