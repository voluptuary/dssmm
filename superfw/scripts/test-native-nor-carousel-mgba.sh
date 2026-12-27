#!/usr/bin/env bash
# Real menu renderer with ROM-backed synthetic NOR records and prefilled cache.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="$root/build/native-nor-carousel"
extra=()
if [[ "${DSSMM_PREVIEW_SAVE_CAROUSEL:-0}" = 1 ]]; then
 out="$root/build/native-workspace"
 extra+=(--save-during-carousel)
fi
if [[ "${DSSMM_CAROUSEL_EFFECTS:-0}" = 1 ]]; then
 out="$root/build/native-carousel-effects"
 extra+=(--carousel-effects --rounded 1 --art-border 1)
fi
emulator="${MGBA_BIN:-/usr/games/mgba}"
for font in ${DSSMM_PREVIEW_FONTS:-1 0}; do
 for scene in ${DSSMM_NOR_SCENES:-16 17 18 19}; do
  if [[ "${DSSMM_PREVIEW_SAVE_CAROUSEL:-0}" = 1 || "${DSSMM_CAROUSEL_EFFECTS:-0}" = 1 ]]; then
   rm -f "$out/native-settings.sav"
  fi
  rm -f "$out"/native-settings-*.png
  python3 "$root/scripts/build-native-settings-preview.py" --scene "$scene" --font "$font" --out "$out" "${extra[@]}"
  SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
   set -euo pipefail
   cd "$1"
   "$2" -1 native-settings.gba >/dev/null 2>&1 &
   emulator_pid=$!
   finish() { kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" 2>/dev/null || true; }
   trap finish EXIT
   # Wait for the ROM completion marker; wall-clock boot/write time varies.
   for attempt in {1..20}; do
    kill -0 "$emulator_pid"
    sleep 1
    xdotool key F12
    sleep 0.2
    if python3 - "$PWD" "$3" <<PYREADY
from pathlib import Path
import sys
sys.path.insert(0,sys.argv[2])
from png_reader import read_rgb_png
screens=list(Path(sys.argv[1]).glob("native-settings-*.png"))
if not screens:sys.exit(1)
w,h,rows=read_rgb_png(max(screens,key=lambda p:p.stat().st_mtime_ns))
ready=(w,h)==(240,160) and all(tuple(rows[y][3*x:3*x+3])==((0,255,0) if x%2==0 else (0,0,255)) for y in range(1,7) for x in range(232,240))
sys.exit(0 if ready else 1)
PYREADY
    then break; fi
   done
  ' _ "$out" "$emulator" "$root/tests"
  python3 - "$out" "$root" "$scene" "$font" <<'PY'
from pathlib import Path
import hashlib,json,os,shutil,sys
out,root=map(Path,sys.argv[1:3]);scene,font=map(int,sys.argv[3:]);sys.path.insert(0,str(root/'tests'))
from png_reader import read_rgb_png
path=max(out.glob('native-settings-*.png'),key=lambda p:p.stat().st_mtime)
w,h,rows=read_rgb_png(path);assert(w,h)==(240,160)
def pixel(x,y):return tuple(rows[y][x*3:x*3+3])
assert all(pixel(x,y)==((0,255,0) if x%2==0 else (0,0,255)) for y in range(1,7) for x in range(232,240)),(
 'Native NOR fixture failed',sum(1<<bit for bit in range(8) if pixel(2*bit,8)==(255,255,255)))
assert not any(pixel(x,y)==(255,0,255) for y in range(16,160) for x in range(240)),'Stale frame pixels remain'
selected=4 if scene in (17,18) else 0
points=((49,40),(49,90),(49,140)) if scene&1 else ((25,67),(120,67),(210,67))
for (x,y),index in (() if os.environ.get('DSSMM_CAROUSEL_EFFECTS')=='1' else zip(points,((selected-1)%5,selected,(selected+1)%5))):
 cube=70+index*20-20
 channels=[((v*31+2)//5) for v in (cube%6,(cube//6)%6,cube//36)]
 expected=tuple((v<<3)|(v>>2) for v in channels)
 assert pixel(x,y)==expected,(scene,font,index,(x,y),pixel(x,y),expected)
shutil.copy2(path,out/f'nor-{scene}-font{font}.png')
record=json.loads((out/'fixture.json').read_text());record['screenshot_sha256']=hashlib.sha256(path.read_bytes()).hexdigest();record['result']='passed'
(out/f'nor-{scene}-font{font}.json').write_text(json.dumps(record,indent=2)+'\n')
if os.environ.get('DSSMM_PREVIEW_SAVE_CAROUSEL')=='1':print('Actual settings lease, write/readback and carousel artwork composition passed together.')
if os.environ.get('DSSMM_CAROUSEL_EFFECTS')=='1':
 cycles=[]
 for sample in range(2):
  bits=[pixel(sample*64+bit*2,8) for bit in range(32)]
  assert all(color in ((0,255,0),(0,0,255)) for color in bits),bits
  cycles.append(sum(1<<bit for bit,color in enumerate(bits) if color==(0,0,255)))
 assert 0<cycles[0]<cycles[1],cycles
 print('Every linked transition pose matched a full redraw with transparent, rounded and bordered art.')
 print(f'Linked mGBA mean cycles/pose: dirty {cycles[0]//10:,}; full {cycles[1]//10:,}.')
print(f'Native NOR carousel scene{scene}/font{font}: focused/neighbors, artwork mode, wrap and frame reuse passed.')
PY
 done
done
