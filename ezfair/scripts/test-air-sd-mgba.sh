#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
export SDL_AUDIODRIVER=dummy
if [[ $# -eq 0 && -n "${AIR_TEST_ASSETS:-}" ]]; then
    set -- --assets "$AIR_TEST_ASSETS"
    echo "AIR mGBA: replaying verified packaged DSSMM assets"
fi
for style in title box saved-title; do
    case "$style" in
        title) python3 scripts/build-air-mgba.py "$@" ;;
        *) python3 scripts/build-air-mgba.py "--$style" "$@" ;;
    esac
    cd build-mgba
    rm -f air-sd-fixture.sav
    xvfb-run -a bash -euc '
    "${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
    pid=$!
    trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
    timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
    sleep 10
'
    python3 - "$style" <<'PY'
from pathlib import Path
import sys

expected = bytes.fromhex("53a1b2c3d4e5f6a7b8c9daebfcad")
if sys.argv[1] == "box":
    expected += bytes.fromhex("be03505253606263")
elif sys.argv[1] == "saved-title":
    expected += bytes([0xbf])
trace = Path("air-sd-fixture.sav").read_bytes()[:len(expected)]
if trace != expected:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} fixture failed: SRAM trace {trace.hex()}")
print(f"AIR mGBA {sys.argv[1]}: SD navigation, Recents and artwork VRAM checks passed")
PY
    cd ..
done

python3 scripts/build-air-mgba.py --carousel "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
art_pixels = trace[31] + (trace[32] << 8) if len(trace) > 32 else 0
if len(trace) <= 32 or trace[29] != 0x54 or trace[30] != 0x55 or art_pixels < 1600:
    raise SystemExit(f"AIR mGBA carousel failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA carousel: chord, navigation, centered mirrored artwork and side scaling passed")
PY
cd ..

python3 scripts/build-air-mgba.py --carousel-box "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
art_pixels = trace[31] + (trace[32] << 8) if len(trace) > 32 else 0
if len(trace) <= 32 or trace[29] != 0x55 or trace[30] != 0x55 or art_pixels < 1600:
    raise SystemExit(f"AIR mGBA Box carousel failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA Box carousel: persisted mode, centered artwork and side scaling passed")
PY
cd ..

for mode in nor-carousel nor-carousel-box nor-list-title nor-list-box; do
    python3 scripts/build-air-mgba.py "--$mode" "$@"
    cd build-mgba
    rm -f air-sd-fixture.sav
    xvfb-run -a bash -euc '
    "${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
    pid=$!
    trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
    timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
    sleep 10
'
    python3 - "$mode" <<'PY'
from pathlib import Path
import sys

trace = Path("air-sd-fixture.sav").read_bytes()
if sys.argv[1].startswith("nor-list-"):
    if trace[36:39] != b"qrs":
        raise SystemExit(f"AIR mGBA {sys.argv[1]} failed: SRAM trace {trace[:40].hex()}")
    print(f"AIR mGBA {sys.argv[1]}: selected art, row movement and stale artwork clearing passed")
    sys.exit()
expected = 0x5a if sys.argv[1] == "nor-carousel-box" else 0x59
if len(trace) <= 33 or trace[33] != expected:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} failed: SRAM trace {trace[:40].hex()}")
if len(trace) <= 35 or trace[35] != 0x65:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} motion failed: SRAM trace {trace[:40].hex()}")
print(f"AIR mGBA {sys.argv[1]}: NOR GBA-code artwork and animated transition passed")
PY
    cd ..
done

python3 scripts/build-air-mgba.py --carousel-motion "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 34 or trace[34] != 0x64:
    raise SystemExit(f"AIR mGBA carousel motion failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA carousel motion: distinct selected art slides through the center viewport")
PY
cd ..

python3 scripts/build-air-mgba.py --favorites "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 22 or trace[22] != 0xF4:
    raise SystemExit("AIR mGBA Favorites fixture failed: saved path was not opened")
print("AIR mGBA Favorites: Help entry, seeded list selection and SD directory navigation passed")
PY
cd ..

python3 scripts/build-air-mgba.py --favorites-write "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 26 or trace[23] != 0xF5 or trace[24] != 0xF6:
    raise SystemExit(f"AIR mGBA Favorites write failed: SRAM trace {trace[:27].hex()}")
if trace[25] == 0 or trace[26] != 0:
    raise SystemExit("AIR mGBA Favorites write failed: SD sector overlay was empty or overflowed")
print("AIR mGBA Favorites: FatFs removal, sector writes and empty-list reload passed")
PY
cd ..

python3 scripts/build-air-mgba.py --favorites-add "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 28 or trace[23] != 0xF5 or trace[28] != 0xFA or trace[22] != 0xF4:
    raise SystemExit(f"AIR mGBA Favorites add failed: SRAM trace {trace[:32].hex()}")
if trace[25] == 0 or trace[26] != 0:
    raise SystemExit("AIR mGBA Favorites add failed: SD sector overlay was empty or overflowed")
print("AIR mGBA Favorites: browser add, persisted path reload and launch navigation passed")
PY
cd ..

python3 scripts/build-air-mgba.py --plugin-launch "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 36 or trace[36] != 0x66:
    raise SystemExit(f"AIR mGBA plugin launch failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA plugin launch: PogoShell IWRAM arguments for a PLUG-resolved file passed")
PY
cd ..

python3 scripts/build-air-mgba.py --boot-last-game "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 37 or trace[37] != 0x67:
    raise SystemExit(f"AIR mGBA Boot to Last game failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA Boot to Last game: SD browser opened at the last played entry")
PY
cd ..

python3 scripts/build-air-mgba.py --quickstart-launch "$@"
cd build-mgba
rm -f air-sd-fixture.sav
xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 10
'
python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 38 or trace[38] != 0x68:
    raise SystemExit(f"AIR mGBA quick-start launch failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA quick-start: held START at boot launched the last played entry")
PY
cd ..

for emu_test in gb-test nes-test image-test a26-test pce-test gbavid-test s8gba-test gbamp3-test; do
    python3 scripts/build-air-mgba.py "--$emu_test" "$@"
    cd build-mgba
    rm -f air-sd-fixture.sav
    xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
sleep 12
'
    python3 - "$emu_test" <<'PY'
from pathlib import Path
import sys

trace = Path("air-sd-fixture.sav").read_bytes()
offset, expected = (46, 0x70) if sys.argv[1] == "gbamp3-test" else (39, 0x69) if sys.argv[1] == "gb-test" else (45, 0x6f) if sys.argv[1] == "s8gba-test" else (44, 0x6e) if sys.argv[1] == "gbavid-test" else (43, 0x6d) if sys.argv[1] == "pce-test" else (42, 0x6c) if sys.argv[1] == "a26-test" else (41, 0x6b) if sys.argv[1] == "image-test" else (40, 0x6a)
if len(trace) <= offset or trace[offset] != expected:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} launch failed: SRAM trace {trace[:44].hex()}")
print(f"AIR mGBA {sys.argv[1]}: full SD-menu load path reached the built-in emulator handoff")
PY
    cd ..
done

for appearance in start-screen start-screen-saved interface-settings; do
    python3 scripts/build-air-mgba.py "--$appearance" "$@"
    cd build-mgba
    rm -f air-sd-fixture.sav
    xvfb-run -a bash -euc '
"${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
timeout 10 xdotool search --sync --limit 1 --pid "$pid" --onlyvisible >/dev/null
python3 - "$1" <<PYREADY
from pathlib import Path
import sys
import time

offset, expected = {"start-screen-saved": (51, 0x87), "interface-settings": (55, 0x94)}.get(
    sys.argv[1], (49, 0x85))
save = Path("air-sd-fixture.sav")
deadline = time.monotonic() + 120
while time.monotonic() < deadline:
    if save.exists() and save.read_bytes()[offset:offset + 1] == bytes([expected]):
        break
    time.sleep(0.1)
PYREADY
' _ "$appearance"
    python3 - "$appearance" <<'PY'
from pathlib import Path
import sys

trace = Path("air-sd-fixture.sav").read_bytes()
if sys.argv[1] == "interface-settings":
    if trace[52:57] != bytes([0x91, 0x92, 0x93, 0x94, 13]) or trace[15] != 0:
        raise SystemExit(f"AIR mGBA Interface settings failed: SRAM trace {trace[:57].hex()}")
    print("AIR mGBA Interface: immediate edits, nested View options, shared SD settings and Back passed")
    sys.exit()
if sys.argv[1] == "start-screen-saved":
    if trace[51:52] != b"\x87":
        raise SystemExit(f"AIR mGBA legacy appearance fallback failed: {trace[:52].hex()}")
    print("AIR mGBA Start: legacy Light/Pale Blue restored when shared appearance keys are absent")
    sys.exit()
if (trace[45:50] != bytes(range(0x81, 0x86)) or trace[50] != 0xff
        or trace[15] != 0):
    raise SystemExit(f"AIR mGBA Start and appearance failed: SRAM trace {trace[:52].hex()}")
print("AIR mGBA Start: boot, SD, Settings-to-Help, Recents navigation and return to Start passed")
PY
    cd ..
done
