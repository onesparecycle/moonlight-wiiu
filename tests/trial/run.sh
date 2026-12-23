#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
${CC:-cc} -Isrc/wiiu -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -no-pie -fno-sanitize-recover=all tests/trial/test.c -o "$d/trial"
"$d/trial"
