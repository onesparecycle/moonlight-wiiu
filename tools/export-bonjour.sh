#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
dest=${1:-"$PWD/WarpU-Bonjour-RC3.2.zip"}
case "$dest" in /*) ;; *) dest="$PWD/$dest" ;; esac
if [ -e "$dest" ]; then echo "Choose a new output file." >&2; exit 1; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
kit="$tmp/WarpU-Bonjour"
mkdir "$kit"
git archive HEAD LICENSE docs/bonjour-kit.md docs/mdns.md docs/bonjour-adapter.md \
    'src/wiiu/mdns.*' 'src/wiiu/bonjour.*' 'src/wiiu/ip_hints.*' 'src/wiiu/pc_list.*' \
    src/wiiu/host_key.h tests/ip_hints tests/mdns tests/bonjour tests/pc_list >"$tmp/src.tar"
tar xf "$tmp/src.tar" -C "$kit"
sed -e "s@(mdns.md)@(docs/mdns.md)@g" -e "s@(bonjour-adapter.md)@(docs/bonjour-adapter.md)@g" "$kit/docs/bonjour-kit.md" > "$kit/README.md"
rm "$kit/docs/bonjour-kit.md"
git rev-parse HEAD >"$kit/REVISION"
(cd "$tmp" && zip -q -X -r "$dest" WarpU-Bonjour)
