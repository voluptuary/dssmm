#!/usr/bin/env bash
# Separate deterministic boots avoid screenshots racing input/repaint.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
if (( $# == 0 )); then set -- {0..8}; fi
python3 "$root/scripts/build-native-menu-preview.py"
for scene in "$@"; do
 python3 - "$root/build" "$scene" <<'PY'
from pathlib import Path
import sys
scene=int(sys.argv[2]);assert 0<=scene<16
(Path(sys.argv[1])/"native-preview.sav").write_bytes(bytes([0xd6,scene,0xaa])+bytes(32765))
PY
 SDL_AUDIODRIVER=dummy xvfb-run -a bash -c '
  set -euo pipefail
  cd "$1"
  "$2" -1 native-preview.gba >/dev/null 2>&1 &
  preview_pid=$!
  trap "kill $preview_pid 2>/dev/null || true; wait $preview_pid 2>/dev/null || true" EXIT
  window=$(timeout 12 xdotool search --sync --limit 1 --pid "$preview_pid" --onlyvisible)
  if [ "$3" = 15 ]; then
    sleep 5
  else
  python3 - "$3" <<PYREADY
from pathlib import Path
import sys,time
expected=bytes([0xd5,int(sys.argv[1]),0xaa])
save=Path("native-preview.sav")
deadline=time.monotonic()+15
while time.monotonic()<deadline:
    if save.read_bytes()[:3]==expected:
        break
    time.sleep(0.1)
else:
    raise SystemExit("Native renderer did not reach the requested scene")
PYREADY
  fi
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
if int(sys.argv[2])==15: assert state[3]==1,'NOR write panel did not render the matched game art'
out=Path(sys.argv[1]);scene=sys.argv[2]
def read_capture(path):
    import struct,zlib
    data=path.read_bytes();assert data[:8]==b'\x89PNG\r\n\x1a\n'
    pos=8;idat=b''
    while pos<len(data):
        n=struct.unpack('>I',data[pos:pos+4])[0];typ=data[pos+4:pos+8];body=data[pos+8:pos+8+n];pos+=12+n
        if typ==b'IHDR': w,h,depth,ctype,_,_,inter=struct.unpack('>IIBBBBB',body)
        elif typ==b'IDAT': idat+=body
    assert depth==8 and ctype==2 and inter==0
    raw=zlib.decompress(idat);stride=w*3;rows=[];prev=bytearray(stride);p=0
    for _ in range(h):
        filt=raw[p];p+=1;cur=bytearray(raw[p:p+stride]);p+=stride
        for i in range(stride):
            a=cur[i-3] if i>=3 else 0;b=prev[i];c=prev[i-3] if i>=3 else 0
            if filt==1: cur[i]=(cur[i]+a)&255
            elif filt==2: cur[i]=(cur[i]+b)&255
            elif filt==3: cur[i]=(cur[i]+(a+b)//2)&255
            elif filt==4:
                pa,pb,pc=abs(b-c),abs(a-c),abs(a+b-2*c)
                cur[i]=(cur[i]+(a if pa<=pb and pa<=pc else b if pb<=pc else c))&255
        rows.append(cur);prev=cur
    return w,h,rows
if int(scene) in (14,15):
    w,h,rows=read_capture(out/('native-scene-'+scene+'.png'))
    def px(x,y): return tuple(rows[y][x*3:x*3+3])
    if int(scene)==14:
        for y in range(20,25):
            ref=set(px(x,y) for x in range(30,35))
            for x in range(36,204):
                assert px(x,y) in ref,('row remnant above panel',x,y,px(x,y),ref)
    if int(scene) in (14, 15):
        assert sum(1 for x in range(36,204) if sum(px(x,25))<180)>150,'panel missing from capture'
        chromatic=sum(1 for y in range(47,111) for x in range(72,168)
            if max(px(x,y))-min(px(x,y))>40)
        assert chromatic>500,('art missing from capture',chromatic)
        mismatches=0
        for dy in range(64):
            for dx in range(96):
                sx,sy=dx*120//96,dy*80//64
                r=(sx*31)//119; g=(sy*31)//79; b=((sx+sy)*31)//198
                expected=tuple((v<<3)|(v>>2) for v in (r,g,b))
                if px(72+dx,47+dy)!=expected: mismatches+=1
        assert mismatches==0,('NOR write art differs from the source thumbnail',mismatches)
record=json.loads((out/'native-preview.json').read_text())
record['scene']=int(scene)
record['screenshot_sha256']=hashlib.sha256((out/('native-scene-'+scene+'.png')).read_bytes()).hexdigest()
(out/('native-scene-'+scene+'.json')).write_text(json.dumps(record,indent=2)+'\n')
PY
done
printf 'Requested native renderer scenes captured; visual fixtures only, no card qualification.\n'
