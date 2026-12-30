#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/ezkernelnew.c" "$work/read-thumbnail.impl.c" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
match = re.search(
    r"^static u16 Read_thumbnail_file\(.*?^\}\s*$", source, re.M | re.S
)
if not match:
    raise SystemExit("missing production Read_thumbnail_file")
Path(sys.argv[2]).write_text(match.group() + "\n")
PY

cc -std=c99 -O2 -Wall -Wextra -Werror \
	-DTHUMB_IMPL="\"$work/read-thumbnail.impl.c\"" \
	"$root/tests/thumbnail-read-host.c" -o "$work/thumbnail-read-host"
"$work/thumbnail-read-host"
