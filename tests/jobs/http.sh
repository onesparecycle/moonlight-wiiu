#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cc -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter \
  -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -pthread \
  -D__WIIU__ -Isrc/wiiu -Ilibgamestream \
  tests/jobs/http.c libgamestream/http.c libgamestream/set_error.c \
  -l:libcurl.so.4 -o "$d/http"
NO_PROXY=127.0.0.1 no_proxy=127.0.0.1 ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} timeout 15 "$d/http"
