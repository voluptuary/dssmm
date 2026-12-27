#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

python3 - "$root/src/menu.c" "$tmp/wrap-helper.inc" <<'PY'
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
match = re.search(
    r"^static bool wrap_enabled_for\(const char \*path\)\n\{.*?^\}",
    source,
    re.M | re.S,
)
if not match:
    raise SystemExit("missing production function: wrap_enabled_for")
Path(sys.argv[2]).write_text(match.group() + "\n")
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror \
	-DWRAP_HELPERS_FILE="\"$tmp/wrap-helper.inc\"" \
	"$root/tests/launcher-wrap-system-host.c" \
	-o "$tmp/launcher-wrap-system-host"
"$tmp/launcher-wrap-system-host"
