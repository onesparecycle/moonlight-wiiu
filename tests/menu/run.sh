#!/bin/bash
set -euo pipefail
out=""
if [[ -n ${1:-} ]]; then
    mkdir -p "$1"
    out=$(realpath "$1")
fi
repo=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
# The host shim supplies the declarations used from these SDK headers.
mkdir coreinit whb gx2 gx2r vpad
touch coreinit/memory.h whb/gfx.h gx2/{draw,registers,utils,texture}.h gx2r/{surface,draw}.h vpad/input.h
# The host image ships libpng's runtime without development headers.
cat > png.h <<'END'
#include <stdint.h>
typedef struct { void *opaque; uint32_t version, width, height, format, flags, colormap_entries, warning_or_error; char message[64]; } png_image;
#define PNG_IMAGE_VERSION 1
#define PNG_FORMAT_RGBA 3
int png_image_begin_read_from_file(png_image *, const char *);
int png_image_finish_read(png_image *, const void *, void *, int32_t, void *);
void png_image_free(png_image *);
END
sources=(-g -no-pie \
    -I. -I"$repo/src/wiiu" -I"$repo/libgamestream" -I"$repo/third_party/moonlight-common-c/src" \
    -idirafter "${FREETYPE_HEADERS:-/usr/include/freetype2}" \
    "$repo/tests/menu/test.c" "$repo/src/wiiu/"ip_{editor,wheel,hints}.c "$repo/src/wiiu/artwork.c" "$repo/src/config.c" "$repo/src/storage.c" "$repo/src/wiiu/"{pc_list,mdns,pair_history}.c "$repo/libgamestream/"{xml,set_error}.c \
    '-DMOONLIGHT_WIIU_PATH="testconf"' -lm -l:libfreetype.so.6 -l:libpng16.so.16 -lexpat)
gcc -O1 -fsanitize=address,undefined -fno-sanitize-recover=all "${sources[@]}" -o sanitized
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} ./sanitized ""
# Keep compiler-inserted sanitizer branches out of the gcov denominator.
mkdir measure
cd measure
gcc -O0 --coverage -I.. "${sources[@]}" -o nav
./nav "$out"
gcov -b -c nav-test.gcno
if [[ -n $out ]]; then
    cp menu.c.gcov font.c.gcov "$out/"
    for shot in *.ppm; do convert "$shot" -strip "$out/${shot%.ppm}.png"; done
fi
