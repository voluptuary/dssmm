#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
target="$root/targets/blue/source/ezbluekernel.c"
motion="$root/targets/blue/source/carousel_motion.h"
python3 - "$target" "$motion" <<'PY'
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
motion = Path(sys.argv[2]).read_text(encoding="utf-8", errors="replace")
assert "setRepeat(10,5);" in source, "fixed 10-frame hold window / 5-frame repeat missing"
assert "Launcher_ThumbNavRepeatDelay" not in source, "adaptive repeat delay must stay removed"
assert "launcher_nav_repeat_delay" not in source, "adaptive repeat limiter must stay removed"
assert "static const u16 progress[] = {85, 158, 211, 243, 256};" in motion, "full 5-frame carousel animation not restored"
print("Fixed launcher timing: 10-frame hold window, 5-frame repeat, full 5-frame animation.")
PY
