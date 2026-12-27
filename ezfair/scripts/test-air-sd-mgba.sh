#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
ROOT_DIR="$PWD"
export SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=x11

# Standardized 2026-12-14: the kernel payload is identical for every
# fixture mode (modes differ only in SD card contents, settings text
# and the scenario byte embedded in the ROM), so build it once and
# reuse it via --payload. Fixture boots run up to three at a time in
# per-case directories and poll the SRAM trace for the expected
# terminal byte instead of sleeping a fixed interval (the deadline
# remains the previous fixed sleep). Assertions are unchanged.
if [[ $# -eq 0 && -n "${AIR_TEST_ASSETS:-}" ]]; then
    set -- --assets "$AIR_TEST_ASSETS"
    echo "AIR mGBA: replaying verified packaged DSSMM assets"
fi
python3 scripts/build-air-mgba.py "$@" >/dev/null
PAYLOAD_CACHE="$PWD/build-mgba/air-mgba-payload.gba"
RUNS="$PWD/build-mgba/runs"
mkdir -p "$RUNS"

CASE_SLOT=0
poll_fixture() {
    # $1=deadline secs, $2=trace offset, $3=expected byte (hex)
    # Each concurrent case gets its own X display: xvfb-run -a races
    # when several cases start together, and a second mGBA window on
    # one display focus-pauses and stalls its scripted sequence.
    local deadline=$1 offset=$2 byte=$3 disp=$4
    local rc=0
    Xvfb ":$disp" -screen 0 1024x768x24 -noreset >"xvfb-$disp.log" 2>&1 &
    local xvfb_pid=$!
    DISPLAY=":$disp" bash -euc '
    for _ in {1..50}; do
        xdpyinfo -display ":$1" >/dev/null 2>&1 && break
        sleep 0.1
    done
    "${MGBA_BIN:-/usr/games/mgba}" -1 air-sd-fixture.gba >mgba.log 2>&1 &
    pid=$!
    trap "kill $pid 2>/dev/null || true; wait $pid 2>/dev/null || true" EXIT
    window=
    for _ in {1..100}; do
      window=$(xdotool search --onlyvisible --pid "$pid" 2>/dev/null | head -n 1 || true)
      if [ -n "$window" ]; then break; fi
      sleep 0.1
    done
    if [ -z "$window" ]; then echo "mGBA window not found" >&2; exit 1; fi
    python3 - "$2" "$3" "$4" <<PYREADY
from pathlib import Path
import sys, time
offset = int(sys.argv[1])
expected = bytes([int(sys.argv[2], 16)])
deadline = time.monotonic() + float(sys.argv[3])
save = Path("air-sd-fixture.sav")
matched = False
while time.monotonic() < deadline:
    if save.exists():
        data = save.read_bytes()
        if len(data) > offset and data[offset:offset + 1] == expected:
            matched = True
            break
    time.sleep(0.1)
if not matched:
    raise SystemExit(f"fixture timed out waiting for SRAM trace byte {expected.hex()} at offset {offset}")
PYREADY
' _ "$disp" "$offset" "$byte" "$deadline" || rc=$?
    kill "$xvfb_pid" 2>/dev/null || true
    wait "$xvfb_pid" 2>/dev/null || true
    return $rc
}

assert_case() {
    local name=$1
    case "$name" in
        title|box|saved-title)
            python3 - "$name" <<'PY'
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
            ;;
        carousel)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
art_pixels = trace[31] + (trace[32] << 8) if len(trace) > 32 else 0
if len(trace) <= 32 or trace[29] != 0x54 or trace[30] != 0x55 or art_pixels < 1600:
    raise SystemExit(f"AIR mGBA carousel failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA carousel: chord, navigation, centered mirrored artwork and side scaling passed")
PY
            ;;
        carousel-box)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
art_pixels = trace[31] + (trace[32] << 8) if len(trace) > 32 else 0
if len(trace) <= 32 or trace[29] != 0x55 or trace[30] != 0x55 or art_pixels < 1600:
    raise SystemExit(f"AIR mGBA Box carousel failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA Box carousel: persisted mode, centered artwork and side scaling passed")
PY
            ;;
        nor-carousel|nor-carousel-box|nor-list-title|nor-list-box)
            python3 - "$name" <<'PY'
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
            ;;
        carousel-motion)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 60 or trace[34] != 0x64 or trace[60] != 0x66:
    raise SystemExit(f"AIR mGBA carousel motion failed: SRAM trace {trace[:40].hex()} marker {trace[60:61].hex()}")
print("AIR mGBA carousel motion: incoming transparent art retains its mask through the slide")
PY
            ;;
        favorites)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 22 or trace[22] != 0xF4:
    raise SystemExit("AIR mGBA Favorites fixture failed: saved path was not opened")
print("AIR mGBA Favorites: Help entry, seeded list selection and SD directory navigation passed")
PY
            ;;
        favorites-write)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 26 or trace[23] != 0xF5 or trace[24] != 0xF6:
    raise SystemExit(f"AIR mGBA Favorites write failed: SRAM trace {trace[:27].hex()}")
if trace[25] == 0 or trace[26] != 0:
    raise SystemExit("AIR mGBA Favorites write failed: SD sector overlay was empty or overflowed")
print("AIR mGBA Favorites: FatFs removal, sector writes and empty-list reload passed")
PY
            ;;
        favorites-add)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 28 or trace[23] != 0xF5 or trace[28] != 0xFA or trace[22] != 0xF4:
    raise SystemExit(f"AIR mGBA Favorites add failed: SRAM trace {trace[:32].hex()}")
if trace[25] == 0 or trace[26] != 0:
    raise SystemExit("AIR mGBA Favorites add failed: SD sector overlay was empty or overflowed")
print("AIR mGBA Favorites: browser add, persisted path reload and launch navigation passed")
PY
            ;;
        plugin-launch)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 36 or trace[36] != 0x66:
    raise SystemExit(f"AIR mGBA plugin launch failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA plugin launch: PogoShell IWRAM arguments for a PLUG-resolved file passed")
PY
            ;;
        boot-last-game)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 37 or trace[37] != 0x67:
    raise SystemExit(f"AIR mGBA Boot to Last game failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA Boot to Last game: SD browser opened at the last played entry")
PY
            ;;
        quickstart-launch)
            python3 - <<'PY'
from pathlib import Path

trace = Path("air-sd-fixture.sav").read_bytes()
if len(trace) <= 38 or trace[38] != 0x68:
    raise SystemExit(f"AIR mGBA quick-start launch failed: SRAM trace {trace[:40].hex()}")
print("AIR mGBA quick-start: held START at boot launched the last played entry")
PY
            ;;
        gb-test|nes-test|image-test|a26-test|pce-test|gbavid-test|s8gba-test|gbamp3-test|gbatxt-test)
            python3 - "$name" <<'PY'
from pathlib import Path
import sys

trace = Path("air-sd-fixture.sav").read_bytes()
offset, expected = (47, 0x71) if sys.argv[1] == "gbatxt-test" else (46, 0x70) if sys.argv[1] == "gbamp3-test" else (39, 0x69) if sys.argv[1] == "gb-test" else (45, 0x6f) if sys.argv[1] == "s8gba-test" else (44, 0x6e) if sys.argv[1] == "gbavid-test" else (43, 0x6d) if sys.argv[1] == "pce-test" else (42, 0x6c) if sys.argv[1] == "a26-test" else (41, 0x6b) if sys.argv[1] == "image-test" else (40, 0x6a)
if len(trace) <= offset or trace[offset] != expected:
    raise SystemExit(f"AIR mGBA {sys.argv[1]} launch failed: SRAM trace {trace[:44].hex()}")
print(f"AIR mGBA {sys.argv[1]}: full SD-menu load path reached the built-in emulator handoff")
PY
            ;;
        start-screen|start-screen-saved|interface-settings)
            python3 - "$name" <<'PY'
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
if (trace[45:50] != bytes(range(0x81, 0x86))
        or trace[50] != (0x86 if sys.argv[1] == "start-screen" else 0xff)
        or trace[58] != (0x88 if sys.argv[1] == "start-screen" else 0xff)
        or trace[15] != 0):
    raise SystemExit(f"AIR mGBA Start and appearance failed: SRAM trace {trace[:52].hex()}")
print("AIR mGBA Start: boot, SD, Settings-to-Help, Recents navigation and return to Start passed")
PY
            ;;

        *)
            echo "unknown AIR fixture case: $name" >&2
            return 1
            ;;
    esac
}

run_case() {
    # $1=name $2=deadline $3=poll offset $4=poll byte(hex) $5..=builder flags
    local name=$1 deadline=$2 offset=$3 byte=$4
    if [[ -n "${AIR_MGBA_CASE:-}" && "$name" != "$AIR_MGBA_CASE" ]]; then
        return
    fi
    shift 4
    local disp=$((171 + (CASE_SLOT % CASE_JOBS)))
    CASE_SLOT=$((CASE_SLOT + 1))
    (
        local dir="$RUNS/$name"
        mkdir -p "$dir"
        cd "$dir"
        python3 "$ROOT_DIR/scripts/build-air-mgba.py" --payload "$PAYLOAD_CACHE" --out-dir "$dir" "$@" || exit 1
        # One retry: a freshly started mGBA instance occasionally
        # stalls its scripted sequence under parallel load (observed
        # on the first launched cases); the retry runs in the same
        # slot with the same card/ROM and full assertions.
        for attempt in 1 2; do
            rm -f air-sd-fixture.sav
            if poll_fixture "$deadline" "$offset" "$byte" "$disp" && assert_case "$name"; then
                exit 0
            fi
            echo "case $name attempt $attempt failed; retrying once" >&2
        done
        exit 1
    ) >"$RUNS/$name.log" 2>&1 &
    case_queue+=("$!:$name")
    sleep 1
    while (( ${#case_queue[@]} >= CASE_JOBS )); do
        local oldest="${case_queue[0]}"
        local pid="${oldest%%:*}"
        if ! wait "$pid"; then
            failures+=("${oldest#*:}")
        fi
        case_queue=("${case_queue[@]:1}")
    done
}

# The verifier runs two more mGBA captures in parallel, so 3 fixture jobs
# (overridable for a standalone run) keeps the 4-core host from oversubscribing.
CASE_JOBS=${AIR_FIXTURE_JOBS:-3}
case_queue=()
failures=()

run_case title 90 13 AD "$@"
run_case box 90 21 63 --box "$@"
run_case saved-title 90 13 AD --saved-title "$@"
run_case carousel 90 30 55 --carousel "$@"
run_case carousel-box 90 30 55 --carousel-box "$@"
run_case nor-carousel 90 33 59 --nor-carousel "$@"
run_case nor-carousel-box 90 33 5A --nor-carousel-box "$@"
run_case nor-list-title 90 38 73 --nor-list-title "$@"
run_case nor-list-box 90 38 73 --nor-list-box "$@"
run_case carousel-motion 90 60 66 --carousel-motion "$@"
run_case favorites 90 22 F4 --favorites "$@"
run_case favorites-write 90 24 F6 --favorites-write "$@"
run_case favorites-add 90 28 FA --favorites-add "$@"
run_case plugin-launch 90 36 66 --plugin-launch "$@"
run_case boot-last-game 90 37 67 --boot-last-game "$@"
run_case quickstart-launch 90 38 68 --quickstart-launch "$@"
run_case gb-test 90 39 69 --gb-test "$@"
run_case nes-test 90 40 6A --nes-test "$@"
run_case image-test 90 41 6B --image-test "$@"
run_case a26-test 90 42 6C --a26-test "$@"
run_case pce-test 90 43 6D --pce-test "$@"
run_case gbavid-test 90 44 6E --gbavid-test "$@"
run_case s8gba-test 90 45 6F --s8gba-test "$@"
run_case gbamp3-test 90 46 70 --gbamp3-test "$@"
run_case gbatxt-test 90 47 71 --gbatxt-test "$@"
run_case start-screen 240 49 85 --start-screen "$@"
run_case start-screen-saved 240 51 87 --start-screen-saved "$@"
run_case interface-settings 240 55 94 --interface-settings "$@"

if [[ -n "${AIR_MGBA_CASE:-}" && ${CASE_SLOT} -eq 0 ]]; then
    printf 'Unknown AIR mGBA case: %s\n' "$AIR_MGBA_CASE" >&2
    exit 2
fi

for entry in "${case_queue[@]}"; do
    if ! wait "${entry%%:*}"; then
        failures+=("${entry#*:}")
    fi
done
for name in "${failures[@]}"; do
    echo "=== AIR mGBA case failed: $name ===" >&2
    cat "$RUNS/$name.log" >&2
done
if (( ${#failures[@]} )); then
    exit 1
fi
if [[ -n "${AIR_MGBA_CASE:-}" ]]; then
    echo "AIR mGBA: selected case $AIR_MGBA_CASE passed"
else
    echo "AIR mGBA: all 27 fixture cases passed"
fi
