#!/usr/bin/env bash
set -uo pipefail

APP_BIN="${1:-./Forscape}"
SAMPLE_SCRIPT="${2:-../test/interpreter_scripts/in/root_finding_terse.π}"

run_expect_timeout() {
    python3 -c '
import subprocess, sys
try:
    proc = subprocess.run(sys.argv[1:], timeout=5)
    print(f"ERROR: {sys.argv[1:]} exited prematurely with code {proc.returncode}", file=sys.stderr)
    sys.exit(1)
except subprocess.TimeoutExpired:
    sys.exit(0)
' "$@"
}

# Launch from fresh build
run_expect_timeout "$APP_BIN" -platform offscreen || exit 1

# Launch with file parameter
run_expect_timeout "$APP_BIN" "$SAMPLE_SCRIPT" -platform offscreen || exit 1

# Launch with app cache
run_expect_timeout "$APP_BIN" -platform offscreen || exit 1
