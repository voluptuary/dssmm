#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
python3 "$repo_root/scripts/generate-interaction-backgrounds.py" --check

python3 - "$repo_root/source/ezkernelnew.c" <<'PYCHECK'
import re, sys
from pathlib import Path

text = Path(sys.argv[1]).read_text(errors="ignore")

def body_of(name):
    start = re.search(rf"(?:static\s+)?(?:u32|void|int)\s+(?:IWRAM_CODE\s+)?{name}\([^;{{]*\)\s*\{{", text)
    assert start, f"missing {name}"
    end = text.index("\n}\n", start.end())
    return text[start.end():end]

# The start-screen thumbnail load writes pReadCache + 0x10000, inside
# the materialized START background (rows ~136+). Both callers must
# invalidate the materialized-BG generation AFTER consuming the
# thumbnail, or the next start draw copies the clobbered tail into
# the button-corner/settings-icon area.
draw = body_of("Launcher_DrawStartLastThumb")
assert "Launcher_LoadThumbnailAtPath" in draw
assert draw.index("Launcher_InvalidateMaterializedBG") > draw.rindex("Launcher_RestoreStartThumbCorners"), \
    "DrawStartLastThumb must invalidate after drawing the thumb"

ensure = body_of("Launcher_StartPreviewEnsureCached")
assert "Launcher_LoadThumbnailAtPath" in ensure
assert ensure.index("Launcher_InvalidateMaterializedBG") > ensure.rindex("Launcher_ScaleThumbToBox"), \
    "StartPreviewEnsureCached must invalidate after scaling the thumb"

slot = body_of("Launcher_LoadThumbCacheForIndex")
assert slot.index("Launcher_InvalidateMaterializedBG") > slot.index("Launcher_LoadThumbDataForIndex"), \
    "LoadThumbCacheForIndex must invalidate after loading a pReadCache slot"

# Load_ThumbnailEx already invalidated for its pReadCache slot writes;
# keep that guard so the two entry points stay consistent.
assert "if(dst == pReadCache + 0x10000)" in body_of("Load_ThumbnailEx")
print("interaction backgrounds: materialized-BG invalidation ordering passed.")
PYCHECK
