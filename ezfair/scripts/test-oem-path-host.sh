#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/ezkernelnew.c" "$work/mirrored-thumbnail.impl.h" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
match = re.search(
    r"^static u16 Read_mirrored_thumbnail\([^;{}]*?\)\s*\{",
    source,
    re.M,
)
if not match:
    raise SystemExit("missing production Read_mirrored_thumbnail")
end = source.index("\n}", match.start()) + 2
Path(sys.argv[2]).write_text(source[match.start():end], encoding="latin1")
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror \
    -I"$work" "$root/tests/oem-path-host.c" -o "$work/oem-path-host"
"$work/oem-path-host"
