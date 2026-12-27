#!/usr/bin/env bash
# Exercise Recent list/carousel rendering in the linked menu under mGBA.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="${DSSMM_RECENT_OUTPUT:-$root/build/native-recent-carousel}"
emulator="${MGBA_BIN:-/usr/games/mgba}"

for theme in ${DSSMM_RECENT_THEMES:-6 7}; do
 for scene in ${DSSMM_RECENT_SCENES:-28 29 30 31 32 33 34}; do
  python3 "$root/scripts/build-native-settings-preview.py" \
   --scene "$scene" --theme "$theme" --out "$out"
  rm -f "$out"/native-settings-*.png "$out"/recent-capture-*.png "$out/native-settings.sav"
  SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
   set -euo pipefail
   out="$1";emulator="$2";tests="$3";scene="$4"
   cd "$out"
   "$emulator" -1 native-settings.gba >/dev/null 2>&1 &
   emulator_pid=$!
   finish() { kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" 2>/dev/null || true; }
   trap finish EXIT
   window=
   for _ in {1..120}; do
    window=$(xdotool search --onlyvisible --pid "$emulator_pid" 2>/dev/null | head -n 1 || true)
    if [ -n "$window" ]; then break; fi
    sleep 0.1
   done
   if [ -z "$window" ]; then echo "mGBA window not found" >&2; exit 1; fi
   xdotool windowfocus --sync "$window"
   capture() {
    slot="$1"
    for attempt in {1..40}; do
     kill -0 "$emulator_pid"
     sleep 0.35
     xdotool key F12
     sleep 0.2
     if python3 - "$PWD" "$tests" <<PYREADY
from pathlib import Path
import sys
sys.path.insert(0,sys.argv[2])
from png_reader import read_rgb_png
screens=list(Path(sys.argv[1]).glob("native-settings-*.png"))
if not screens:sys.exit(1)
w,h,rows=read_rgb_png(max(screens,key=lambda p:p.stat().st_mtime_ns))
def marker(start):
 return (w,h)==(240,160) and all(tuple(rows[y][3*x:3*x+3])==((0,255,0) if x%2==0 else (0,0,255)) for y in range(1,7) for x in range(start,start+8))
sys.exit(0 if marker(224) or marker(232) else 1)
PYREADY
     then
      latest="$(ls -t native-settings-*.png | head -n 1)"
      cp "$latest" "recent-capture-$slot.png"
      return
     fi
    done
    echo "mGBA did not reach the native Recent scene marker" >&2
    return 1
   }
   capture 1
  ' _ "$out" "$emulator" "$root/tests" "$scene"

  python3 - "$out" "$root" "$scene" "$theme" <<'PY'
from pathlib import Path
import shutil
import sys
out,root=map(Path,sys.argv[1:3])
scene,theme=map(int,sys.argv[3:])
sys.path.insert(0,str(root/'tests'))
from png_reader import read_rgb_png

def read(name):
    width,height,rows=read_rgb_png(out/name)
    assert (width,height)==(240,160),(name,width,height)
    def pixel(x,y):
        return tuple(rows[y][x*3:x*3+3])
    return pixel

captures=[read('recent-capture-1.png')]

def marker(pixel):
    return all(pixel(x,y)==((0,255,0) if x%2==0 else (0,0,255))
               for y in range(1,7) for x in range(224,232)) or \
           all(pixel(x,y)==((0,255,0) if x%2==0 else (0,0,255))
               for y in range(1,7) for x in range(232,240))
assert all(marker(pixel) for pixel in captures),'Native Recent fixture failed'

if scene in (28,29,30,31,34):
    shutil.copy2(out/'recent-capture-1.png',
                 out/f'recent-scene{scene}-theme{theme}.png')
    vertical=scene in (29,31)
    box=scene in (30,31)
    points=((49,40),(49,90),(49,140)) if vertical else \
           ((25,67),(120,67),(210,67)) if box else \
           ((50,67),(120,67),(190,67))
    selected=[2 if scene==34 else 1]
    for pixel,focus in zip(captures,selected):
        for (x,y),index in zip(points,((focus-1)%3,focus,(focus+1)%3)):
            value=70+index*20-20
            channels=[((v*31+2)//5) for v in
                      (value%6,(value//6)%6,value//36)]
            expected=tuple((v<<3)|(v>>2) for v in channels)
            assert pixel(x,y)==expected,(scene,theme,focus,(x,y),pixel(x,y),expected)

if scene==32:
    shutil.copy2(out/'recent-capture-1.png',out/f'recent-list-theme{theme}.png')
    (out/'recent-list-capture.png').write_bytes((out/'recent-capture-1.png').read_bytes())
if scene==33:
    shutil.copy2(out/'recent-capture-1.png',out/f'recent-empty-theme{theme}.png')
    empty=read('recent-capture-1.png')
    full=read('recent-list-capture.png')
    assert all(full(x,y)==empty(x,y) for y in range(16,20) for x in range(160)), \
        'Recent row overlaps the top bar'
    assert any(full(x,y)!=empty(x,y) for y in range(20,36) for x in range(20,180)), \
        'First Recent list row is not visible below the top bar'
print(f'Native Recent scene{scene}/theme{theme}: screenshot checks passed.')
PY
 done
done
