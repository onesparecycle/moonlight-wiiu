#!/bin/bash
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
gcc -std=gnu11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  -I"$repo/src/wiiu" '-DMOONLIGHT_WIIU_PATH="."' -Dsocket=mock_socket \
  -Dsetsockopt=mock_setsockopt -Dsendto=mock_sendto -Dclose=mock_close \
  "$repo/tests/wake/test.c" "$repo/src/wiiu/wake.c" -o wake_test
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} ./wake_test
