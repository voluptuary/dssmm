#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
python3 - "$root/source/ezkernelnew.c" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
assert "setRepeat(10,5);" in source, "AIR browser must use the fixed 10/5 repeat cadence"
start = source.index("static void Animate_Carousel_Move(")
end = source.index("\n}\n", start) + 3
motion = source[start:end]
assert "static const u16 progress[] = {85, 158, 211, 243, 256};" in motion
assert "frame < (int)(sizeof(progress) / sizeof(progress[0]))" in motion
assert "VBlankIntrWait();" in motion
print("AIR launcher repeat cadence and five-frame carousel animation passed.")
PY
