#!/usr/bin/env bash
# Shared host detection for the POSIX helper scripts.

AGRI_SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[1]:-$0}")" && pwd)"
AGRI_ROOT="$(cd "$AGRI_SCRIPTS_DIR/.." && pwd)"

if [[ -n "${PYTHON:-}" ]]; then
  AGRI_PYTHON="$PYTHON"
elif command -v python3 >/dev/null 2>&1; then
  AGRI_PYTHON="$(command -v python3)"
elif command -v python >/dev/null 2>&1; then
  AGRI_PYTHON="$(command -v python)"
else
  echo "Python 3 is required (set PYTHON to its path)." >&2
  exit 1
fi

platformio() {
  if command -v pio >/dev/null 2>&1; then
    pio "$@"
  else
    "$AGRI_PYTHON" -m platformio "$@"
  fi
}
