#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Package the committed components without streaming code, local state or Git data.
set -eu
cd "$(dirname "$0")/.."
dest=${1:-"$PWD/WiiU-System-UI-RC3.2.zip"}
case "$dest" in /*) ;; *) dest="$PWD/$dest" ;; esac
if [ -e "$dest" ]; then echo "Output exists. Choose a new path." >&2; exit 1; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
kit="$tmp/WiiU-System-UI"
mkdir "$kit"
git archive --format=tar HEAD LICENSE docs/ip-editor.md docs/ip-wheel.md docs/ip-platform.md \
    docs/ip-hints.md docs/system-ui.md src/wiiu/font.c src/wiiu/font.h src/wiiu/system_ui.h \
    src/wiiu/ui_geometry.h 'src/wiiu/ip_*' 'src/wiiu/shaders/font_texture.*' \
    tests/system_ui tests/ip_hints tests/ip_wheel tests/ip_editor tests/menu/host.h \
    samples/ip_editor > "$tmp/code.tar"
tar -xf "$tmp/code.tar" -C "$kit"
sed -e 's|(../samples/|(samples/|g' -e 's|(ip-|(docs/ip-|g' -e 's|(system-ui.md)|(docs/system-ui.md)|g' "$kit/docs/ip-editor.md" > "$kit/README.md"
rm "$kit/docs/ip-editor.md"
git rev-parse HEAD > "$kit/REVISION"
(cd "$tmp" && zip -q -X -r "$dest" WiiU-System-UI)
