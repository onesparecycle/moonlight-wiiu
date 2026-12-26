#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ ! -x .venv/bin/python ]; then
  python3 -m venv .venv
fi
if ! cmp -s tools/requirements-lab.txt .venv/warpu-installed.txt; then
  .venv/bin/python -m pip install -r tools/requirements-lab.txt
  cp tools/requirements-lab.txt .venv/warpu-installed.txt
fi
exec .venv/bin/python tools/studio.py
