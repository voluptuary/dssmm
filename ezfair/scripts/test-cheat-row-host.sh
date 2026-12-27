#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 - "$root/source/showcht.c" "$work/cheat.impl.c" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
parts = []
for name in ("str2hex", "Analyze_KEYVAL"):
    start = source.index(f"unsigned long {name}(") if name == "str2hex" else source.index("void Analyze_KEYVAL(")
    end = source.index("\n}\n", start) + 3
    parts.append(source[start:end])
Path(sys.argv[2]).write_text("\n".join(parts))
PY

gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-sign-compare -Wno-unused-parameter \
	-I"$root/source/ff16" -DCHEAT_IMPL="\"$work/cheat.impl.c\"" \
	"$root/tests/cheat-row-host.c" -o "$work/cheat-row-host"
"$work/cheat-row-host"
