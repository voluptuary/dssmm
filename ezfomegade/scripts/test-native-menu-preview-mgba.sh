#!/usr/bin/env bash
# Separate deterministic boots avoid screenshots racing input/repaint.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$root/build"
if (( $# == 0 )); then set -- {0..8}; fi
preview_args=()
if [[ "${DSSMM_PREVIEW_DARK:-0}" == 1 ]]; then
    preview_args+=(--dark)
fi
python3 "$root/scripts/build-native-menu-preview.py" "${preview_args[@]}"
for scene in "$@"; do
 python3 - "$root/build" "$scene" <<'PY'
from pathlib import Path
import sys
scene=int(sys.argv[2]);assert 0<=scene<14
(Path(sys.argv[1])/"native-preview.sav").write_bytes(bytes([0xd6,scene,0xaa])+bytes(32765))
PY
 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy flock "$root/build/xvfb.lock" xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
  set -euo pipefail
  cd "$1"
  "$2" -1 native-preview.gba >/dev/null 2>&1 &
  preview_pid=$!
  trap "kill $preview_pid 2>/dev/null || true; wait $preview_pid 2>/dev/null || true" EXIT
  window=
  for _ in {1..120}; do
    window=$(xdotool search --onlyvisible --pid "$preview_pid" 2>/dev/null | head -n 1 || true)
    if [ -n "$window" ]; then break; fi
    sleep 0.1
  done
  if [ -z "$window" ]; then echo "mGBA window not found" >&2; exit 1; fi
  python3 - "$3" <<PYREADY
from pathlib import Path
import sys,time
expected=bytes([0xd5,int(sys.argv[1]),0xaa])
save=Path("native-preview.sav")
deadline=time.monotonic()+15
while time.monotonic()<deadline:
    state=save.read_bytes()
    if state[:3]==expected:
        if state[7]!=0x5a:
            raise SystemExit("System art/favourite lookup policy check failed")
        break
    time.sleep(0.1)
else:
    raise SystemExit("Native renderer did not reach the requested scene")
PYREADY
  rm -f native-preview-*.png
  sleep 0.1
  xdotool key --window "$window" F12
  for attempt in {1..40}; do
    compgen -G "native-preview-*.png" >/dev/null && break
    sleep 0.1
  done
  python3 - "$3" <<PY
from pathlib import Path
import sys,struct
p=max(Path(".").glob("native-preview-*.png"),key=lambda p:p.stat().st_mtime_ns)
data=p.read_bytes();assert data[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",data[16:24])==(240,160)
assert len(data)>1000,"Unexpected blank preview capture"
Path("native-scene-"+sys.argv[1]+".png").write_bytes(data)
PY
 ' _ "$root/build" "${MGBA_BIN:-/usr/games/mgba}" "$scene"
 python3 - "$root/build" "$scene" <<'PY'
from pathlib import Path
import sys,json,hashlib
state=(Path(sys.argv[1])/'native-preview.sav').read_bytes()
assert state[:3]==bytes([0xd5,int(sys.argv[2]),0xaa]),'Native renderer did not finish requested scene'
assert state[7]==0x5a,'System art/favourite lookup policy check failed'
if int(sys.argv[2])==11:
    assert state[8]==0x5a, f'List selection/scroll background comparison failed: {state[8]}'
    print('List selection and scroll matched full redraws with transparent artwork.')
out=Path(sys.argv[1]);scene=sys.argv[2]
record=json.loads((out/'native-preview.json').read_text())
record['scene']=int(scene)
record['screenshot_sha256']=hashlib.sha256((out/('native-scene-'+scene+'.png')).read_bytes()).hexdigest()
(out/('native-scene-'+scene+'.json')).write_text(json.dumps(record,indent=2)+'\n')
PY
done
printf 'Requested native renderer scenes captured; visual fixtures only, no card qualification.\n'
