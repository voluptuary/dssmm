#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root/source/ezkernelnew.c" "$work/recent-under-test.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("#define AIR_RECENT_PATH")
end = source.index("static u32 show_recently_play(", start)
Path(sys.argv[2]).write_text(source[start:end])
PY
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$work" -I"$root/source/ff16" \
    "$root/tests/recents-host.c" -o "$work/test"
"$work/test"
