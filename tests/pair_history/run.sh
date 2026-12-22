#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
repo=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
${CC:-cc} -std=gnu11 -O1 -Wall -Wextra -Werror -g -no-pie \
    -fsanitize=address,undefined -fno-sanitize-recover=all -I"$repo/src/wiiu" \
    '-DMOONLIGHT_WIIU_PATH="."' -Drename=mock_rename \
    "$repo/tests/pair_history/test.c" "$repo/src/wiiu/pair_history.c" -o history
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
# Each invocation starts a new process to exercise a cold cache.
./history empty
./history add
./history read
./history rename-error
./history read
./history forget
./history forgotten
./history limit
./history newest
cp runtime/paired-hosts.bin pristine
printf 'X' >>runtime/paired-hosts.bin
./history rejected
head -c 10 pristine >runtime/paired-hosts.bin
./history rejected
cp pristine runtime/paired-hosts.bin
printf 'X' | dd of=runtime/paired-hosts.bin bs=1 seek=6 conv=notrunc 2>/dev/null
./history rejected
printf 'truncated' >runtime/paired-hosts.bin
printf 'abandoned' >runtime/paired-hosts.tmp
./history add
./history read
./history hot
rmdir runtime
touch runtime
./history read-only
echo 'Pairing history checks passed'
