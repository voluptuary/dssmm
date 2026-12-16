#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
python3 - "$root/targets/blue/source/ezbluekernel.c" <<'PY'
from pathlib import Path
import re
import sys
source = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
scaled = re.findall(r"launcher_nav_repeat_delay\s*=\s*Launcher_ThumbNavRepeatDelay\(\)([^;]*);", source)
assert len(scaled) == 6, f"expected six artwork-carousel repeat assignments, got {len(scaled)}"
assert all(value.strip() == "/ 5" for value in scaled), scaled
assert "launcher_nav_repeat_delay = Launcher_ListNavRepeatDelay();" in source
assert all(frames // 5 == 0 for frames in (1, 2, 3))
print("Thumbnail-carousel repeat waits are scaled to one fifth; plain-list delay is unchanged.")
PY
