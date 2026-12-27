#!/usr/bin/env bash
# Boot the real linked settings/menu code in mGBA over its SRAM-backed virtual
# SD card, then corrupt that card in the ways a real one fails and require every
# boot to stay alive and render. Not card-protocol or physical qualification.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="$root/build/native-settings"
emulator="${MGBA_BIN:-/usr/games/mgba}"
python3 "$root/scripts/build-native-settings-preview.py"
rm -f "$out/native-settings.sav" "$out"/native-settings-*.png

# $1 is "down" to move the settings selector ten rows before the screenshot.
launch_mgba() {
	rm -f "$out"/native-settings-*.png
	SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" bash -c '
		set -euo pipefail
		cd "$1"
		"$2" -1 native-settings.gba >/dev/null 2>&1 &
		emulator_pid=$!
		finish() { kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" 2>/dev/null || true; }
		trap finish EXIT
		sleep 6
		kill -0 "$emulator_pid"
		if [ "$3" = down ]; then
			for n in 1 2 3 4 5 6 7 8 9 10; do
				xdotool keydown Down
				sleep 0.1
				xdotool keyup Down
				sleep 0.2
			done
		fi
		xdotool key F12
		sleep 1
	' _ "$out" "$emulator" "$1"
}

# $1 = boot label, $2 = marker (top-right success), frame (bottom frame), or
# corrupt (only: a 240x160, non-blank, live screen).
check_screen() {
	python3 - "$out" "$root/tests" "$1" "$2" <<'PY'
from pathlib import Path
import sys
out=Path(sys.argv[1]);sys.path.insert(0,sys.argv[2])
from png_reader import read_rgb_png
screens=sorted(out.glob('native-settings-*.png'),key=lambda p:p.stat().st_mtime);assert screens,'mGBA screenshot missing'
path=screens[-1];w,h,rows=read_rgb_png(path);assert(w,h)==(240,160)
mode=sys.argv[4]
if mode=='corrupt':
	colors={bytes(rows[y][x*3:x*3+3]) for y in range(0,160,8) for x in range(0,240,8)}
	assert len(colors)>4, 'corrupt boot rendered a blank screen'
	print('mGBA corrupt-settings boot',sys.argv[3],'rendered without hanging.')
else:
	start=232 if mode=='marker' else 224
	assert all(tuple(rows[y][x*3:x*3+3])==((0,255,0) if x%2==0 else (0,0,255)) for y in range(1,7) for x in range(start,240)), 'Native settings save/boot validation did not reach success marker'
	if mode=='frame':
		import struct
		original=struct.unpack('<38400H',(Path(sys.argv[2]).parent/'assets/backgrounds/light-settings.rgb555').read_bytes())
		for y in range(149,152):
			for x in range(112,224):
				pixel=original[y*240+x];rgb=tuple(((pixel>>b)&31)*8+(((pixel>>b)&31)>>2) for b in (0,5,10))
				assert tuple(rows[y][x*3:x*3+3])==rgb,'Selection/text crossed the bottom frame'
	assert (out/'native-settings.sav').exists(),'mGBA virtual SD save was not persisted'
	(out/('boot-'+sys.argv[3]+'.png')).write_bytes(path.read_bytes())
	print('mGBA native settings boot'+sys.argv[3]+' passed (real linked ARM menu/settings/FatFs, virtual SRAM SD).')
PY
}

for boot in 1 2; do
	[ "$boot" = 2 ] && keys=down || keys=none
	launch_mgba "$keys"
	[ "$boot" = 2 ] && mode=frame || mode=marker
	check_screen "$boot" "$mode"
done
cp "$out/native-settings.sav" "$out/native-settings.pristine.sav"

# Corrupt the virtual SD image between boots. The kernel must recover or fall
# back to defaults without hanging, and every corrupt image must still render.
# Each case starts again from the pristine post-boot image; the settings-file
# cases target the real SETTINGS.TXT directory entry and cluster chain.
corrupt() {
	python3 - "$out/native-settings.pristine.sav" "$out/native-settings.sav" "$1" <<'PY'
from pathlib import Path
import struct
import sys
pristine,target,pattern=sys.argv[1:4]
d=bytearray(Path(pristine).read_bytes())
bps=struct.unpack_from('<H',d,11)[0];spc=d[13]
rsvd=struct.unpack_from('<H',d,14)[0];nfats=d[16]
root_entries=struct.unpack_from('<H',d,17)[0];spf=struct.unpack_from('<H',d,22)[0]
fat=rsvd*bps;root=fat+nfats*spf*bps;data=root+root_entries*32

def cluster_off(cluster):
	return data+(cluster-2)*spc*bps

def fat_next(cluster):
	value=struct.unpack_from('<H',d,fat+cluster+cluster//2)[0]
	return value>>4 if cluster&1 else value&0xfff

def chain(first):
	out=[]
	while 2<=first<0xff8 and len(out)<4096:
		out.append(first);first=fat_next(first)
	return out

entry=next((off for off in range(0,len(d)-32,32) if d[off:off+11]==b'SETTINGSTXT'),-1)
if pattern.startswith('settings-'):
	assert entry>=0,'SETTINGS.TXT directory entry not found in the virtual SD image'
	first=struct.unpack_from('<H',d,entry+26)[0];size=struct.unpack_from('<I',d,entry+28)[0]
	blocks=chain(first);capacity=len(blocks)*spc*bps
	assert blocks and size,'SETTINGS.TXT has no content'

if pattern=='xor':
	for i in range(0,min(len(d),65536),7):
		d[i]^=0x5a
elif pattern=='erased':
	d[:]=b'\xff'*len(d)
elif pattern=='zeroed':
	d[:]=bytes(len(d))
elif pattern=='boot-sector':
	d[0:512]=b'\xff'*512
elif pattern=='fat':
	for copy in range(nfats):
		start=fat+copy*spf*bps;d[start:start+spf*bps]=b'\xff'*(spf*bps)
elif pattern=='root-dir':
	d[root:root+root_entries*32]=b'\xa5'*(root_entries*32)
elif pattern=='settings-binary':
	payload=(bytes(range(256))*((size+255)//256))[:size]
	for index,cluster in enumerate(blocks):
		count=min(spc*bps,size-index*spc*bps);off=cluster_off(cluster)
		d[off:off+count]=payload[index*spc*bps:index*spc*bps+count]
elif pattern=='settings-hostile':
	payload=(b'Theme = '+b'A'*4000+b'\n\xff\xfe\x00 = value\nColour = Dark Blue\n'
		b'View mode = \n= missing key\n  Wrap list = On\r\n' + b'# comment without newline')
	full=(payload*((size+len(payload)-1)//len(payload)))
	for index,cluster in enumerate(blocks):
		count=min(spc*bps,size-index*spc*bps);off=cluster_off(cluster)
		d[off:off+count]=full[index*spc*bps:index*spc*bps+count]
elif pattern=='settings-size-lie':
	struct.pack_into('<I',d,entry+28,0xffff)
	payload=(b'Theme = Light\n'*((capacity+15)//16))[:capacity]
	for cluster in blocks:
		off=cluster_off(cluster);d[off:off+spc*bps]=payload[:spc*bps];payload=payload[spc*bps:]
else:
	raise SystemExit('unknown corruption pattern '+pattern)
Path(target).write_bytes(d)
print('applied',pattern,'corruption to the virtual SD image')
PY
}

# One boot per pattern, plus a second boot for the settings-parser cases so the
# image the first boot leaves behind must itself remain bootable.
for pattern in xor erased zeroed boot-sector fat root-dir settings-binary settings-hostile settings-size-lie; do
	corrupt "$pattern"
	launch_mgba none
	check_screen "$pattern" corrupt
	case "$pattern" in
	settings-*) launch_mgba none; check_screen "$pattern-after" corrupt ;;
	esac
done
