#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
python3 scripts/build-air-mgba.py
cd build-mgba
rm -f air-sd-fixture.sav
export SDL_AUDIODRIVER=dummy
xvfb-run -a bash -euc '
    "${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
    pid=$!
    trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
    window=$(timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible)
    xdotool windowfocus --sync "$window"
    sleep 2
    xdotool keydown Down
    sleep 0.2
    xdotool keyup Down
    sleep 0.5
    xdotool keydown Up
    sleep 0.2
    xdotool keyup Up
    sleep 0.5
    # The mGBA default keyboard map uses S for R and X for A.
    for keystroke in s s s x; do
        xdotool keydown "$keystroke"
        sleep 0.12
        xdotool keyup "$keystroke"
        sleep 0.35
    done
    xdotool key F12
    sleep 1
'
python3 - <<'PY'
from pathlib import Path
trace = Path("air-sd-fixture.sav").read_bytes()[:11]
if trace != bytes([0x53, 0xa1, 0xb2, 0xc3, 0xd4, 0xe5, 0xf6, 0xa7, 0xb8, 0xc9, 0xda]):
    raise SystemExit(f"AIR mGBA SD fixture failed: SRAM trace {trace.hex()}")
print("AIR mGBA: FAT32 mounted, plugin and NES fixture read, GBA header read, themed SD highlight moves down and up, Recents selects the matching SD file")
PY
