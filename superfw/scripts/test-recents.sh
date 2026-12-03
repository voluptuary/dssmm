#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
gcc -O1 -g -Wall -Wextra -Werror -Wno-unused-function -Wno-sign-compare -fsanitize=address,undefined -fno-pie -no-pie \
 -ffunction-sections -fdata-sections -I "$root" -I "$root/src" \
 "$root/tests/recent-test.c" "$root/src/recent.c" "$root/src/util.c" -Wl,--gc-sections -o "$tmp/test"
"$tmp/test"
python3 - "$root/src/menu.c" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
start = source.index("static void browser_open_gba(")
end = source.index("\n#ifdef SUPPORT_NORGAMES", start)
body = source[start:end]
snapshot = body.index("strbcpy(stable_filename, fn, sizeof(stable_filename));")
reorder = body.index("insert_recent_fn(")
assert snapshot < reorder and "fn = stable_filename;" in body[:reorder]
print("GBA launch snapshots its path before recent-list reordering.")
PY
