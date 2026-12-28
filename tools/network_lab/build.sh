#!/bin/sh
# Native queue harness only. No Wii U SDK, installed ENet or network access.
set -eu
if [ "$#" -lt 1 ] || [ "$#" -gt 2 ] || { [ "$#" = 2 ] && [ "$2" != --sanitize ]; }; then
    echo "usage: $0 OUTPUT [--sanitize]" >&2
    exit 2
fi
lab=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
common="$lab/../../third_party/moonlight-common-c"
out=$1
if [ "${2-}" = --sanitize ]; then
    set -- -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
    if [ "$(uname -s)" = Linux ]; then set -- "$@" -no-pie; fi
else
    set -- -O2
fi
"${CC:-cc}" -std=gnu11 -Wall -Wextra "$@" \
    -I"$common/src" -I"$common/enet/include" -I"$common/reedsolomon" \
    "$lab/replay.c" "$common/src/RtpVideoQueue.c" "$common/reedsolomon/rs.c" -o "$out"
