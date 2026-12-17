#!/bin/bash
# AC4 MSL verification: structure phase everywhere, metal -c compile
# phase on macOS/CI (iphoneos SDK, macosx fallback). See verify_msl.py
# header for exit codes (0 pass, 1 structure fail, 2 compile fail,
# 3 environment/storage). All arguments pass through, e.g.:
#   tools/verify_msl.sh                  # auto
#   tools/verify_msl.sh --mode structure # Linux phase only
#   tools/verify_msl.sh --mode compile --jobs 8
set -u
cd "$(dirname "$0")/.." || exit 3
exec "${PYTHON:-python3}" tools/verify_msl.py "$@"
