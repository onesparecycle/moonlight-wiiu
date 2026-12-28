#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
export QT_QPA_PLATFORM=offscreen
for test in decoder decoder_compare pacing_test color_decision field_report_test field_test studio_field; do
    echo "Testing $test"
    python3 "tests/autolab/$test.py"
done
