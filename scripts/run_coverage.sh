#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"
"$AGRI_PYTHON" -m pip install gcovr==8.8
rm -rf "$AGRI_ROOT/.pio/build/native_coverage"
platformio test -e native_coverage -f test_native
"$AGRI_PYTHON" -m gcovr --root . --filter 'lib/agrirover_core/' \
  --filter 'lib/agrirover_api/' --exclude 'test/' --print-summary --txt
