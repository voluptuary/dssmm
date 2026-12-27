#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/GBApatch.c" "$work/patch-write.impl.h" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
match = re.search(r"^void Write\([^;{}]*?\)\s*\{", source, re.M)
if not match:
    raise SystemExit("missing production Write")
end = source.index("\n}", match.start()) + 2
Path(sys.argv[2]).write_text(source[match.start():end], encoding="latin1")
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror \
    -I"$work" "$root/tests/patch-write-host.c" -o "$work/patch-write-host"
"$work/patch-write-host"
