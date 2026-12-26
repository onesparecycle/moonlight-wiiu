#!/bin/bash
# Host suite. Pass an output directory to keep the menu previews and gcov files.
set -euo pipefail
cd "$(dirname "$0")/.."
export MBEDTLS_DIR=${MBEDTLS_DIR:-"$PWD/../mbed-host"}
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}
export UBSAN_OPTIONS=halt_on_error=1
for lib in mbedcrypto mbedx509; do
    test -f "$MBEDTLS_DIR/library/lib$lib.a" || {
        echo 'Set MBEDTLS_DIR to a built mbedTLS 2.28.x source tree.' >&2
        exit 1
    }
done
san="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie"
sh tests/trial/run.sh
sh tests/link/run.sh
sh tests/live/run.sh
sh tests/live_worker/run.sh
python3 tests/qa/test.py
sh tests/proc/run.sh
python3 tests/hbl/test.py
sh tests/ax/run.sh
python3 tests/trial/inspect.py
sh tests/system_ui/run.sh
sh tests/ip_hints/run.sh
sh tests/ip_wheel/run.sh
sh tests/ip_platform/run.sh
sh tests/ip_editor/run.sh
sh tests/config/run.sh
sh tests/server/run.sh
python3 tests/lichii_apps/test.py
sh tests/storage/run.sh
sh tests/mdns/run.sh
sh tests/bonjour/run.sh
sh tests/pc_list/run.sh
sh tests/pair_history/run.sh
sh tests/jobs/run.sh
sh tests/jobs/http.sh
sh tests/wake/run.sh
sh tests/shelf/run.sh
sh tests/quick/run.sh
python3 tests/quick/routes.py
python3 tools/check_donors.py
python3 tools/donor_report.py --selftest
bash tests/session/run.sh
sh tests/pairing/run.sh
bash tests/pairing/rollback.sh
sh tests/touch/run.sh
CFLAGS="$san" python3 tests/color/run.py
python3 tests/color/gx2.py
python3 tests/color/gated.py
CFLAGS="$san" python3 tests/media/run.py
CFLAGS="$san" python3 tests/telemetry/test.py
CFLAGS=-fsanitize=undefined python3 tests/dsu/test_wire.py
CFLAGS="$san" sh tests/dsu_net/run.sh
sh tests/dsu_pad/run.sh
CFLAGS="$san" sh experimental/steam/check.sh
sh tests/steam/pad.sh
bash tests/steam/interop.sh
timeout 30s sh tests/steam/transport.sh
timeout 30s sh tests/steam/lifecycle.sh
bash tests/menu/run.sh "${1:-}"
echo "RC host checks passed"
