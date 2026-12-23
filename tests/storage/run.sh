#!/bin/sh
set -eu
umask 077
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
cd "$(dirname "$0")/../.."
m=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
tmp=$(mktemp -d)
trap 'chmod -R u+rwX "$tmp" && rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  -Isrc -Ilibgamestream -Ithird_party/moonlight-common-c/src -I"$m/include" \
  '-DWARPU_PATH="new"' '-DWARPU_LEGACY_PATH="old"' \
  tests/storage/test.c src/config.c src/storage.c \
  libgamestream/conf.c libgamestream/set_error.c libgamestream/mkcert.c \
  "$m/library/libmbedx509.a" "$m/library/libmbedcrypto.a" -o "$tmp/test"
cd "$tmp"
# Exercise the same pairing generator and loader used on the console. Never
# touch the real SD card or reuse a developer's identity.
./test generate one
./test generate two
printf 'address = legacy.local\n' > legacy.conf
printf 'address = current.local\n' > current.conf
# A first install can fail before there is any Moonlight data to migrate.
printf sentinel > new
./test blocked
test "$(cat new)" = sentinel
test ! -e old
rm new
./test defaults
test -d new
test ! -e old
mkdir -p old/runtime old/artwork
cp -R one old/keys
cp legacy.conf old/moonlight-ng.conf
printf synthetic > old/keys/steam-example.bin
printf synthetic > old/artwork/7.png
printf synthetic > old/private
{ printf WOL1; dd if=/dev/zero bs=4192 count=1 2>/dev/null; } > old/runtime/wake-hosts.bin
./test legacy.local paired
cmp legacy.conf old/moonlight-ng.conf
cmp legacy.conf new/warpu.conf
for file in client.pem key.pem uniqueid.dat; do
    cmp "one/$file" "old/keys/$file"
    cmp "one/$file" "new/keys/$file"
done
test ! -e new/private
test ! -e new/artwork
test ! -e new/keys/steam-example.bin
cmp old/runtime/wake-hosts.bin new/runtime/wake-hosts.bin
test -f new/migration-v1.done
rm -r new/keys new/warpu.conf new/runtime
./test defaults
test ! -e new/keys
test ! -e new/warpu.conf
test ! -e new/runtime

# A manually installed config does not preempt the complete Sunshine identity.
rm -r new
mkdir new
cp current.conf new/warpu.conf
./test current.local paired
cmp one/key.pem new/keys/key.pem
cmp current.conf new/warpu.conf
rm -r new
mkdir -p new/runtime
cp -R two new/keys
printf existing > new/runtime/wake-hosts.bin
./test legacy.local paired
cmp two/key.pem new/keys/key.pem
test "$(cat new/runtime/wake-hosts.bin)" = existing

# Existing installations work without a writeable marker or an old directory.
rm new/migration-v1.done
chmod -R a-w new
./test legacy.local paired
mv old other
./test legacy.local paired
mv other old
chmod -R u+rwX new
rm -r new
mkdir -p new/keys
cp two/client.pem new/keys
./test legacy.local
cmp two/client.pem new/keys/client.pem
test ! -e new/keys/key.pem
test ! -e new/keys/uniqueid.dat
rm -r new

# Incomplete, mismatched and malformed identities must not trigger creation
# of replacement keys. A stale stage must never be merged or overwritten.
for fault in partial mismatched invalid oversized symlink interrupted; do
    rm -r old/keys
    cp -R one old/keys
    case "$fault" in
      partial) rm old/keys/key.pem ;;
      mismatched) cp two/key.pem old/keys/key.pem ;;
      invalid) printf '................' > old/keys/uniqueid.dat ;;
      oversized) dd if=/dev/zero of=old/keys/client.pem bs=4096 count=1 2>/dev/null ;;
      symlink) rm old/keys/key.pem; ln -s ../../one/key.pem old/keys/key.pem ;;
      interrupted) mkdir -p new/keys.import; printf sentinel > new/keys.import/key.pem ;;
    esac
    ./test blocked
    test ! -e new/keys
    test ! -e new/migration-v1.done
    if test "$fault" = interrupted; then
        test "$(cat new/keys.import/key.pem)" = sentinel
    else
        test ! -e new/keys.import
    fi
    rm -r new
done

# An empty legacy key directory or Steam-only installation needs no import.
rm -r old/keys
mkdir old/keys
printf synthetic > old/keys/steam-example.bin
mv old/moonlight-ng.conf old/moonlight-ng.conf.bak
printf 'autostream = true\n' >> old/moonlight-ng.conf.bak
printf bad > old/runtime/wake-hosts.bin
./test legacy.local backup
test ! -e new/keys
test ! -e new/warpu.conf
test ! -e new/runtime/wake-hosts.bin
cmp old/moonlight-ng.conf.bak new/warpu.conf.bak
rm -r new

# Config staging is non-destructive, even with an interrupted copy.
mkdir new
printf sentinel > new/warpu.conf.import
./test blocked
test "$(cat new/warpu.conf.import)" = sentinel
test ! -e new/warpu.conf.bak
rm -r new
printf 'a\000b' > old/moonlight-ng.conf
./test blocked
test ! -e new/warpu.conf
test ! -e new/warpu.conf.import
echo 'PASS WarpU SD migration, identity integrity, recovery, read-only and interrupted installs'
