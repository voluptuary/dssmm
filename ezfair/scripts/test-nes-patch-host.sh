#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/GBApatch.c" "$work/nes-patch.impl.h" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
parts = []
for name in ("CheckNes", "PatchNes"):
    match = re.search(r"^(?:void|bool)\s+(?:IWRAM_CODE\s+)?" + name +
                      r"\([^;{}]*?\)\s*\{", source, re.M)
    if not match:
        raise SystemExit(f"missing production {name}")
    end = source.index("\n}", match.start()) + 2
    parts.append(source[match.start():end])
Path(sys.argv[2]).write_text("\n".join(parts), encoding="latin1")
PY

gcc -std=c99 -O1 -Wall -Wextra -Werror \
    -I"$work" "$root/tests/nes-patch-host.c" -o "$work/nes-patch-host"
"$work/nes-patch-host"
