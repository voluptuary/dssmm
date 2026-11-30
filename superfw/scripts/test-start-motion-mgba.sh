#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
repo="$(cd "$root/.." && pwd)"
out="$root/build/start-motion"
python3 "$root/scripts/build-native-settings-preview.py" --scene 10 --font 1 --reference --topbar 6 --showcase --out "$out"
python3 "$repo/scripts/record-menu-preview.py" --rom "$out/native-settings.gba" --out "$out/start-motion.gif" --frames 48 --fps 30 --keys Up
python3 - "$out/start-motion.gif" <<'PY'
from PIL import Image,ImageSequence
import sys
image=Image.open(sys.argv[1]);frames=[frame.convert('RGB').crop((48,84,432,276)).tobytes() for frame in ImageSequence.Iterator(image)]
# The cropped Start panels do not contain the clock. Intermediate images must
# differ from both endpoint selections, proving visible motion rather than a jump.
motion=len(set(frames));assert motion>=3,f'Start selector jumped ({motion} distinct frames)'
assert frames[0]!=frames[-1],'Up did not change the selected panel'
print(f'Native Start selection: {motion} distinct transition frames')
PY
