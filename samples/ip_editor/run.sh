#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
src=$root/src/wiiu
sample=$root/samples/ip_editor
out=${1:-"$root/build/ip_editor"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Production font.c uses the SDK symbols provided by the in-memory host shim.
mkdir "$tmp"/coreinit "$tmp"/whb "$tmp"/gx2 "$tmp"/gx2r "$tmp"/shaders
(cd "$tmp" && touch coreinit/memory.h whb/gfx.h gx2/draw.h gx2/registers.h \
    gx2/utils.h gx2r/surface.h gx2r/draw.h shaders/font_texture.h)

set -- -std=gnu11 -O1 -g -UNDEBUG -I"$tmp" -I"$root/tests/menu" -I"$src"
if [ "${SANITIZE:-0}" = 1 ]; then
    set -- "$@" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie
    export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
fi
if [ -n "${FREETYPE_HEADERS:-}" ]; then
    set -- "$@" -idirafter "$FREETYPE_HEADERS" -l:libfreetype.so.6
else
    flags=$(pkg-config --cflags --libs freetype2)
    # shellcheck disable=SC2086
    set -- "$@" $flags
fi
"${CC:-cc}" "$sample/sample.c" "$sample/host.c" "$src/ip_editor.c" \
    "$src/ip_view.c" "$src/ip_hints.c" "$src/ip_wheel.c" "$@" -lm -o "$tmp/demo"
(cd "$tmp" && ./demo)
converter=convert
if command -v magick >/dev/null 2>&1; then converter=magick; fi
for name in settings wheel keypad; do
    "$converter" "$tmp/$name.ppm" -strip "$out/$name.png"
done
printf 'IP editor sample passed. PNGs in %s\n' "$out"
