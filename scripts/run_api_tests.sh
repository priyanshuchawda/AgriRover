#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"
"$AGRI_PYTHON" -m pip install -r requirements-test.txt
bash scripts/build_bridge.sh
"$AGRI_PYTHON" -m pytest tests/api -v
