#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$root/build"
if ! python3 "$root/scripts/build-native-launch-preview.py" --matrix > "$root/build/native-launch-build.log" 2>&1; then
 cat "$root/build/native-launch-build.log" >&2
 exit 1
fi
for case in fat-sfn exfat exfat-long quick-clean quick-addon pocketnes-plugin image-plugin gbavid-plugin a26-plugin pce-plugin s8gba-plugin ngpgba-plugin gbamp3-plugin txt-plugin; do
 out="$root/build/native-launch/$case"
 python3 - "$out" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])/'native-launch.sav'
if p.exists():p.unlink()
PY
 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy flock "$root/build/xvfb.lock" xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
  set -euo pipefail
  cd "$1"
  "${MGBA_BIN:-/usr/games/mgba}" -1 native-launch.gba >/dev/null 2>&1 &
  launch_pid=$!
  trap "kill $launch_pid 2>/dev/null || true; wait $launch_pid 2>/dev/null || true" EXIT
  window=
  for _ in {1..120}; do
    window=$(xdotool search --onlyvisible --pid "$launch_pid" 2>/dev/null | head -n 1 || true)
    if [ -n "$window" ]; then break; fi
    sleep 0.1
  done
  if [ -z "$window" ]; then echo "mGBA window not found" >&2; exit 1; fi
  python3 - <<PYREADY
from pathlib import Path
import time
save=Path("native-launch.sav")
deadline=time.monotonic()+20
while time.monotonic()<deadline:
    if save.exists() and save.read_bytes()[:3][2:] in (bytes([0xaa]), bytes([0xee])):
        break
    time.sleep(0.1)
else:
    raise SystemExit("Native launch did not write a terminal state")
PYREADY
 ' _ "$out"
 python3 - "$out" "$case" <<'PY'
from pathlib import Path
import sys,json,hashlib
out=Path(sys.argv[1]);case=sys.argv[2];saved=(out/'native-launch.sav').read_bytes()
expected=190 if case=='quick-addon' else 46 if case in ('pocketnes-plugin','image-plugin','gbavid-plugin','a26-plugin','pce-plugin','s8gba-plugin','ngpgba-plugin','gbamp3-plugin','txt-plugin') else 255 if case=='exfat-long' else 254
assert saved[:3]==bytes([0xd7,expected,0xaa]),f'{case}: launch stage trace {saved[:8].hex()}'
frames=saved[6]|(saved[7]<<8)
assert 0 < frames < 600, f'{case}: emulated launch took {frames} frames (budget 600)'
if case in ('pocketnes-plugin','image-plugin','gbavid-plugin','a26-plugin','pce-plugin','s8gba-plugin','ngpgba-plugin','gbamp3-plugin','txt-plugin'):
 assert saved[3]==3,f'{case}: bootmode {saved[3]} != 3 (plugin handoff; PocketNES is ROM-entry 3 on Omega -- bootmode 5 here would aP-depack the raw payload)'
record=json.loads((out/'fixture.json').read_text());record.update(status='all launch stages reached handoff',trace=saved[:8].hex(),emulator='stock SDL mGBA 0.11.0, Xvfb, no BIOS')
(out.parent/(case+'.json')).write_text(json.dumps(record,indent=2)+'\n')
print(f'OMEGA native mGBA {case}: A/quick launch resolves file and reaches all stages through page0x200 handoff (hardware seams mocked).')
PY
done
