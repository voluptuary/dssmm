#!/usr/bin/env bash
# Render actual optimized firmware screens; seed stale art only in the back page.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="$root/build/native-settings"
emulator="${MGBA_BIN:-/usr/games/mgba}"
# The settings test intentionally leaves its final corruption case in the
# virtual SD image. Re-run it and restore the saved clean image so this visual
# matrix never boots from a stale/corrupt fixture left by another test.
bash "$root/scripts/test-native-settings-mgba.sh"
cp "$out/native-settings.pristine.sav" "$out/native-settings.sav"
python3 "$root/scripts/build-native-settings-preview.py" --scene 0 >/dev/null
nor_supported=$(python3 -c 'import json,sys;print(int(json.load(open(sys.argv[1]))["nor_supported"]))' "$out/fixture.json")
for font in ${DSSMM_PREVIEW_FONTS:-1 0}; do
for scene in ${DSSMM_PREVIEW_SCENES:-1 2 3 4 5 6 7 8 9 10 11 12 13 14 20 21 22 36 37}; do
 if [[ ( "$scene" = 4 || "$scene" = 13 ) && "$nor_supported" = 0 ]]; then continue; fi
 python3 "$root/scripts/build-native-settings-preview.py" --scene "$scene" --font "$font" --theme "${DSSMM_PREVIEW_THEME:-6}" --topbar "${DSSMM_PREVIEW_TOPBAR:-0}"
 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
  set -euo pipefail
  cd "$1"
  "$2" -1 native-settings.gba >/dev/null 2>&1 &
  emulator_pid=$!
  finish() { kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" 2>/dev/null || true; }
  trap finish EXIT
  sleep 5
  xdotool key F12
  sleep 1
 ' _ "$out" "$emulator"
 python3 - "$out" "$root" "$scene" "$font" "${DSSMM_PREVIEW_THEME:-6}" <<'PY'
from pathlib import Path
import hashlib,struct,sys
out,root=map(Path,sys.argv[1:3]);scene=int(sys.argv[3]);font=int(sys.argv[4]);dark=int(sys.argv[5])==7;sys.path.insert(0,str(root/'tests'))
from png_reader import read_rgb_png
path=max(out.glob('native-settings-*.png'),key=lambda p:p.stat().st_mtime)
w,h,rows=read_rgb_png(path);assert(w,h)==(240,160)
assert all(tuple(rows[y][x*3:x*3+3])==((0,255,0) if x%2==0 else (0,0,255)) for y in range(1,7) for x in range(232,240)),'Native boot/renderer did not complete'
assert not any(tuple(row[x*3:x*3+3])==(255,0,255) for row in rows[16:] for x in range(240)),'Stale carousel pixels remain behind menu'
source=struct.unpack('<38400H',(root/('assets/backgrounds/'+('dark' if dark else 'light')+'-settings.rgb555')).read_bytes())
points=[]
if scene in (10,15):
 points=[]
elif scene in (9,20,21,22,25,36):
 points=[(x,y,x) for y in (149,150,151) for x in range(112,224)]
elif scene==37:
 # Topic pages use the lined Info panel; its content is asserted below and
 # the header is procedural, so there is no raw-background row to compare.
 points=[]
elif scene==26:
 points=[(x,y,x) for y in (149,150,151) for x in range(112,158)]
else:
 for y in range(21,152):
  for x in (2,3,234,235,236,237):points.append((x,y,x+12 if x<4 else x-10))
 for y in range(23,150):points.append((4,y,226 if dark else 14))
 for y in (21,22,149,150,151):
  for x in range(4,234):points.append((x,y,(226 if dark else 14) if x==4 and y==149 else 120))
for x,y,sx in points:
 pixel=source[y*240+sx];expected=tuple((((pixel>>b)&31)<<3)|(((pixel>>b)&31)>>2) for b in (0,5,10))
 assert tuple(rows[y][x*3:x*3+3])==expected,f'Scene{scene}: text/selection crossed frame at{x},{y}'
if scene in (36,37):
 # Help must actually render text over the settings background, not just
 # frame. Count changed pixels inside the content area and require ink in
 # every expected row band (five topics, or seven topic lines).
 rgb=lambda x,y:tuple(rows[y][x*3:x*3+3])
 bg=lambda x,y:tuple((((source[y*240+x]>>b)&31)<<3)|(((source[y*240+x]>>b)&31)>>2) for b in (0,5,10))
 bands=range(5) if scene==36 else range(7)
 for band in bands:
  if scene==36:
   y=24+band*14
   columns=range(19,112)
  else:
   y=26+band*(14 if font==1 else 16)
   columns=range(20,220)
  ink=sum(1 for yy in range(y,y+12) for x in columns if rgb(x,yy)!=bg(x,yy))
  assert ink>20,f'Scene{scene}: Help row {band} has no rendered text'
if scene==20 and font==1 and not dark:
 # DE glyphs/baseline identical; owner-directed -4px label shift (x23->19,
 # so long labels fit the panel), so the mask window shifts with the text.
 ink=bytes(tuple(rows[y][x*3:x*3+3])==(0,0,0) for y in range(24,38) for x in range(19,107))
 assert hashlib.sha256(ink).hexdigest()=='f2dea33a40d39673aca4ec2fe1bc4e29c19211cf8dfd222721228f4dd2b96212','Settings label baseline differs from DE reference'
if scene==15:
 rgb=lambda x,y:tuple(rows[y][x*3:x*3+3])
 colors={rgb(x,y)for y in (0,18)for x in (*range(178,184),*range(234,240))}
 assert len(colors)==1,'Topbar selector inherited gradient colors or stopped above the 19px bar'
if scene in (13,14):
 # At 50%, the corrected 200px fill begins at (20,78), including its top/left edges.
 rgb=lambda x,y:tuple(rows[y][x*3:x*3+3])
 fill=rgb(20,78)
 assert all(rgb(x,y)==fill for y in range(78,94) for x in range(20,120)),'Progress fill has gaps'
 assert rgb(120,78)!=fill and rgb(18,78)!=fill and rgb(20,76)!=fill,'Progress fill crossed its outline/percentage'
(out/f'visual-{scene}-font{font}.png').write_bytes(path.read_bytes())
print(f'Native mGBA scene{scene}/font{font}: frame pixels intact; seeded carousel cleared.')
PY
done
done

for theme in 6 7; do
for artwork in list title box; do
 python3 "$root/scripts/build-native-settings-preview.py" --scene 27 --font 1 --theme "$theme" \
  --recent-title "Native Save Fixture.gba" --pending-art "$artwork" >/dev/null
 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
  set -euo pipefail
  cd "$1"
  "$2" -1 native-settings.gba >/dev/null 2>&1 &
  emulator_pid=$!
  finish() { kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" 2>/dev/null || true; }
  trap finish EXIT
  sleep 5
  xdotool key F12
  sleep 1
 ' _ "$out" "$emulator"
 python3 - "$out" "$root" "$theme" "$artwork" <<'PY'
from pathlib import Path
import struct,sys
out,root=map(Path,sys.argv[1:3]);theme=int(sys.argv[3]);artwork=sys.argv[4]
sys.path.insert(0,str(root/'tests'))
from png_reader import read_rgb_png
path=max(out.glob('native-settings-*.png'),key=lambda p:p.stat().st_mtime)
w,h,rows=read_rgb_png(path);assert(w,h)==(240,160)
rgb=lambda x,y:tuple(rows[y][x*3:x*3+3])
assert all(rgb(x,y)==((0,255,0) if x%2==0 else (0,0,255))
           for y in range(1,7) for x in range(232,240)),'Native pending-save renderer did not complete'
dark=theme==7
source=struct.unpack('<38400H',(root/('assets/backgrounds/'+('dark' if dark else 'light')+'-settings.rgb555')).read_bytes())
points=[]
for y in range(21,152):
 for x in (2,3,234,235,236,237):points.append((x,y,x+12 if x<4 else x-10))
for y in range(23,150):points.append((4,y,226 if dark else 14))
for y in (21,22,149,150,151):
 for x in range(4,234):points.append((x,y,(226 if dark else 14) if x==4 and y==149 else 120))
for x,y,sx in points:
 pixel=source[y*240+sx]
 expected=tuple((((pixel>>b)&31)<<3)|(((pixel>>b)&31)>>2) for b in (0,5,10))
 assert rgb(x,y)==expected,f'Pending-save panel frame escaped at {x},{y}'
if artwork=='title':
 left,right=74,164
elif artwork=='box':
 left,right=90,150
else:
 left=right=None
if left is not None:
 fill=rgb(left,63)
 assert fill!=rgb(left-1,63) and fill!=rgb(right,63),'Artwork is not contained at the selected native size'
 assert rgb(left,62)!=fill and rgb(right-1,123)!=fill,'Artwork does not start at the expected y=63 position or overlaps the save-status row'
 assert all(rgb(x,y)==fill for y in range(63,123) for x in range(left,right)),f'{artwork} artwork was stretched, clipped, or overwritten'
else:
 assert all(rgb(20,y)==rgb(219,y) for y in range(68,81)),'List artwork row escaped its selection bounds'
 assert any(rgb(x,y)!=rgb(20,y) for y in range(68,81) for x in range(68,210)),'List mode omitted the saved game title'
(out/f'visual-pending-save-theme{theme}-{artwork}.png').write_bytes(path.read_bytes())
print(f'Native mGBA pending-save theme{theme}/{artwork}: artwork and panel bounds passed.')
PY
done
done
