#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/ezkernelnew.c" "$work/apply-theme.inc" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
match = re.search(r"^static void Apply_theme_mode\(void\)\n\{.*?^\}", source, re.M | re.S)
if not match:
    raise SystemExit("missing production Apply_theme_mode")
Path(sys.argv[2]).write_text(match.group())
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror \
    -DTHEME_IMPL="\"$work/apply-theme.inc\"" \
    "$root/tests/launcher-auto-theme-host.c" -o "$work/launcher-auto-theme-host"
"$work/launcher-auto-theme-host"
