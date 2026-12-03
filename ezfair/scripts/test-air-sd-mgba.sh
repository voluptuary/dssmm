#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
export SDL_AUDIODRIVER=dummy
for style in title box; do
    if [ "$style" = box ]; then
        python3 scripts/build-air-mgba.py --box "$@"
    else
        python3 scripts/build-air-mgba.py "$@"
    fi
    cd build-mgba
    rm -f air-sd-fixture.sav
    xvfb-run -a bash -euc '
    "${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
    pid=$!
    trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
    timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
    sleep 4
'
    python3 - "$style" <<'PY'
from pathlib import Path
import sys

expected = bytes.fromhex("53a1b2c3d4e5f6a7b8c9daebfcad")
if sys.argv[1] == "box":
    expected += bytes([0xbe])
trace = Path("air-sd-fixture.sav").read_bytes()[:len(expected)]
if trace != expected:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} fixture failed: SRAM trace {trace.hex()}")
print(f"AIR mGBA {sys.argv[1]}: SD navigation, Recents and artwork VRAM checks passed")
PY
    cd ..
done
