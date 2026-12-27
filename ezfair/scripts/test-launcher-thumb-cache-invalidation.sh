#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/ezkernelnew.c" "$work/carousel-cache.impl.h" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
parts = []
for name in ("Clear_Carousel_Thumbnail_Cache", "Cache_Carousel_Thumbnail"):
    match = re.search(r"^static void " + name + r"\([^;{}]*?\)\s*\{", source, re.M)
    if not match:
        raise SystemExit(f"missing production {name}")
    end = source.index("\n}", match.start()) + 2
    parts.append(source[match.start():end])
Path(sys.argv[2]).write_text("\n".join(parts))
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror \
    -I"$work" "$root/tests/launcher-thumb-cache-invalidation-host.c" \
    -o "$work/launcher-thumb-cache-invalidation-host"
"$work/launcher-thumb-cache-invalidation-host"
