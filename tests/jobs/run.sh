#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -no-pie -pthread -Isrc/wiiu tests/jobs/test.c -o "$d/test"
timeout 10 "$d/test"
echo 'Control jobs cancel, interruption and join passed'
