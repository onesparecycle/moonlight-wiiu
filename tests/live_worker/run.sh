#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -O1 -g -pthread -no-pie \
  -fsanitize=address,undefined -fno-sanitize-recover=all -Itests/live_worker \
  tests/live_worker/test.c -o "$work/live_worker"
"$work/live_worker"
