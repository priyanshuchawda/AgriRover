#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
cd "$AGRI_ROOT"
cppcheck --enable=warning,style --std=c++17 lib src simulation test
