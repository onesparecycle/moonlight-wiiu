#!/bin/sh
# Use only the selected C files and headers. No network or upstream build scripts.
set -eu
cd "$(dirname "$0")"
pin=$(cat upstream.commit)
test "${#pin}" = 40
case "$pin" in *[!a-f0-9]*) exit 1 ;; esac
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for f in pb.c pb.h session.h util.h; do
    cp "../../third_party/steamlink/$f" "$work/$f"
done
cmp ../../third_party/steamlink/LICENSE LICENSE.steamlink-muos
compile() {
    "$@" -std=c11 -O2 -Wall -Wextra -Werror -I"$work"
}
compile "${CC:-cc}" ${CFLAGS:-} test_wire.c "$work/pb.c" -o "$work/wire"
"$work/wire"
compile "${CC:-cc}" ${CFLAGS:-} bridge.c test_bridge.c -o "$work/bridge"
"$work/bridge"
compile "${CC:-cc}" ${CFLAGS:-} -pthread bridge.c test_threads.c -o "$work/threads"
"$work/threads"
if [ "${1:-}" = --ppc ]; then
    for f in "$work/pb.c" test_wire.c bridge.c test_bridge.c; do
        compile powerpc-eabi-gcc -mcpu=750 -meabi -mhard-float -c "$f" -o "$work/$(basename "$f").o"
    done
    echo "PowerPC objects compiled (no emulation or hardware execution)"
fi
