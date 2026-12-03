#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# Synthetic upstream-like image: random UI + known LX16 tail
python3 - "$TMP" <<'PY'
from pathlib import Path
import hashlib, struct, json, sys
import random
random.seed(1)
tmp=Path(sys.argv[1])
ASSET_SIZE=1074848; LX16_OFF=0x95000; LX16_SIZE=0x716A0
img=bytearray(random.getrandbits(8) for _ in range(ASSET_SIZE))
# normalize GBA image region bit15 to 0 for lossless PNG round-trip
for i in range(0, LX16_OFF, 2):
    img[i+1] &= 0x7F
lx=bytes(random.getrandbits(8) for _ in range(LX16_SIZE))
img[LX16_OFF:LX16_OFF+LX16_SIZE]=lx
# write a fake "upstream" with known hashes by patching tool? easier: write tool-compatible image
# We'll just test by invoking with env-overridden hashes via a wrapper
up=tmp/'upstream.bin'; up.write_bytes(img)
(tmp/'hashes.json').write_text(json.dumps({
  'upstream_sha256': hashlib.sha256(img).hexdigest(),
  'lx16_sha256': hashlib.sha256(lx).hexdigest(),
}))
PY

# Patch tool hashes for test by creating a wrapper
python3 - "$TMP" <<'PY'
from pathlib import Path
import sys, json, re
tmp=Path(sys.argv[1])
h=json.loads((tmp/'hashes.json').read_text())
src=Path('scripts/image_bin_tool.py').read_text()
src=src.replace('UPSTREAM_IMAGE_SHA256 = "a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101"',
                f'UPSTREAM_IMAGE_SHA256 = "{h["upstream_sha256"]}"',1)
src=src.replace('LX16_SHA256 = "f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67"',
                f'LX16_SHA256 = "{h["lx16_sha256"]}"',1)
(tmp/'image_bin_tool.py').write_text(src)
PY

TOOL="python3 $TMP/image_bin_tool.py"
$TOOL extract --upstream "$TMP/upstream.bin" --out "$TMP/extract"
$TOOL build --dir "$TMP/extract" --upstream "$TMP/upstream.bin" --out "$TMP/rebuilt.bin"
$TOOL verify "$TMP/rebuilt.bin"

# round-trip must be byte-identical
python3 - "$TMP/upstream.bin" "$TMP/rebuilt.bin" <<'PY'
from pathlib import Path, sys
a,b=Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes()
assert a==b, 'round-trip mismatch'
print('round-trip OK')
PY

# LX16 corruption must be rejected
python3 - "$TMP/rebuilt.bin" "$TMP/bad.bin" <<'PY'
from pathlib import Path, sys
b=bytearray(Path(sys.argv[1]).read_bytes())
b[0x95000]^=1
Path(sys.argv[2]).write_bytes(b)
PY
if $TOOL verify "$TMP/bad.bin" 2>/dev/null; then echo "should have failed"; exit 1; fi
echo "AIR image.bin tool: extract/build/verify/round-trip/LX16-guard OK"
