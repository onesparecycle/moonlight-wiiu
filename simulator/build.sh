#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
dest=${1:-simulator/out}
mkdir -p "$dest"
compiler=${ZIG:-zig}
set -- -target wasm32-wasi -std=gnu11 -Oz -g0 \
  -Isimulator/shim -Isrc -Isrc/wiiu -Ilibgamestream -Ithird_party/moonlight-common-c/src \
  '-DWARPU_PATH="warpu"' -D_GNU_SOURCE -D_WASI_EMULATED_SIGNAL
sources="simulator/bridge.c simulator/canvas.c src/config.c src/wiiu/menu_touch.c src/wiiu/ip_view.c
  src/wiiu/ip_editor.c src/wiiu/ip_hints.c src/wiiu/ip_wheel.c src/wiiu/pc_list.c
  src/wiiu/mdns.c simulator/panel.c src/wiiu/pair_history.c"
# Extract the exact project dependency set for the embedded source archive.
for unit in $sources; do
    "$compiler" cc "$@" -MM "$unit"
done > "$dest/sources.d"
"$compiler" cc "$@" -mexec-model=reactor -Wl,-z,stack-size=1048576 $sources -o "$dest/warpu.wasm"
python3 simulator/pack.py "$dest" "$compiler"
