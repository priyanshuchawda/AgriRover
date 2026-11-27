#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"

bash scripts/test_native.sh
bash scripts/run_simulation.sh
bash scripts/static_analysis.sh
bash scripts/build_firmware.sh
bash scripts/build_bridge.sh
bash scripts/run_api_tests.sh
