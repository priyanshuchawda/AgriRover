#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"
platformio run -e nodemcuv2
platformio run -e nodemcuv2 -t buildfs
