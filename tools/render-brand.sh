#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Regenerate WUHB and Homebrew Launcher textures from the same vector artwork.
set -eu
cd "$(dirname "$0")/../res"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
converter=convert
if command -v magick >/dev/null 2>&1; then converter=magick; fi

inkscape brand.svg --export-id=splash --export-id-only --export-area=0:0:1280:720 \
    --export-width=3840 --export-filename="$tmp/splash.png"
inkscape brand.svg --export-id=icon --export-id-only --export-width=1024 \
    --export-filename="$tmp/icon.png"

inkscape brand.svg --export-id=hbl --export-id-only --export-width=1024 \
    --export-filename="$tmp/hbl.png"

render() {
    "$converter" "$tmp/$1.png" -filter Lanczos -resize "$2!" -depth 8 -strip \
        -interlace none -define png:compression-level=9 "PNG24:$tmp/$3.png"
    mv "$tmp/$3.png" "$3.png"
}
render splash 1280x720 bootTvTex
render splash 854x480 bootDrcTex
render icon 128x128 iconTex
mkdir -p "$tmp/hbl" hbl
render hbl 256x96 hbl/icon
