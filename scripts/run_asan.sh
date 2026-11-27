#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"
platformio test -e native_asan -f test_native
