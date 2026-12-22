# Wii U menu host tests

From the repository root, run `bash tests/menu/run.sh`. Pass a fresh output directory,
for example `bash tests/menu/run.sh /tmp/menu-review`, to retain PNG previews
and annotated gcov files for menu.c and font.c. A run uses two isolated, temporary
configuration directories. Existing SD card files are never opened.

Use Linux, GCC with gcov and ASan/UBSan, FreeType 2, Expat and DejaVu Sans.
On Debian install `build-essential libfreetype-dev libexpat1-dev fonts-dejavu-core`
and, for PNG previews only, ImageMagick. Set FREETYPE_HEADERS to the absolute
directory containing ft2build.h if needed. Leak checking defaults off for
ptrace-based runners. Set `ASAN_OPTIONS=detect_leaks=1` on a compatible host.

The first pass uses sanitizers. The second runs the same inputs at -O0 with
coverage alone, so sanitizer branches do not affect the results. Use the
per-source **Lines executed** and **Taken at least once** percentages from
gcov. The latter counts each branch outcome, including untaken alternatives.
The all-files total includes test code.

The harness exercises real config persistence and XML decoding, every option,
app paging, invalid titles, address boundaries, cancelled changes, host
switching, offline, pairing, active sessions, and failed allocations and saves.
It observes the CPU surface for blank labels, text exceeding its slot, overlapping
ink bounds, overwrites of sampled text pixels, unsafe margins and row padding.
A deliberately oversized host title may be ellipsized. A separate dense footer
case exercises resizing. Captures use fictitious hosts and PINs.

Input, host replies, system font delivery and GX2 calls are simulated.
The images show the 1280 × 720 CPU texture with DejaVu Sans. Verify system font
metrics, TV overscan, GamePad scaling and legibility, physical controls, actual
host sessions and device storage separately on Wii U.


The app grid optionally loads PNG artwork from
`/vol/external01/wiiu/apps/warpu/artwork/<app-id>.png`, where `<app-id>`
is the positive numeric ID supplied by the host. IDs are not namespaced by
host, so hosts with the same ID share the same image. Images are limited to
1024 pixels per dimension; malformed, missing, or oversized images use the
placeholder. Up to six 84×84 RGBA tiles are kept in memory, and each page is
read only when opened or changed. Reopen the app list after replacing artwork.
The host tests require the libpng 16 runtime and cover valid and invalid files,
cache reuse, and reload on reopening. Actual SD performance and images should
also be verified on hardware.

## WarpU picker and credits

The menu fixture renders a simulated search, network failure, no results,
multiple interfaces, historical pairing, custom ports, touch selection,
manual .local entry, pagination and full profiles. It checks that an A press
on an empty list cannot choose a host arriving in the same frame. Home →
Down → A and touch both reach the credits. The session harness separately
checks socket cleanup and the endpoint passed to the streaming client.
