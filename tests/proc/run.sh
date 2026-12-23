#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir "$d/gx2" "$d/coreinit" "$d/proc_ui" "$d/sysapp"
echo 'typedef struct { int unused; } GX2Texture;' > "$d/gx2/texture.h"
# test.c supplies the WUT calls and records the callbacks from the real proc.c.
touch "$d/coreinit/foreground.h" "$d/coreinit/title.h" "$d/coreinit/systeminfo.h" \
      "$d/proc_ui/procui.h" "$d/sysapp/launch.h"
${CC:-cc} -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter -O1 -g \
    -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
    -I"$d" -Isrc/wiiu -Ithird_party/moonlight-common-c/src tests/proc/test.c -o "$d/proc"
# Start each scenario with fresh static state. Exercise re-init separately.
for title in hbl jp us eu ordinary; do
    for exit in user system early; do
        "$d/proc" "$title" "$exit"
    done
done
"$d/proc" hbl reinit
echo 'ProcUI: HBL, Mii Maker JP/US/EU and ordinary title lifecycle passed'
