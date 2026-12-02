#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="$root/build/mgba"

for theme in 6 7; do
for screen in 4 5 6; do
  PREVIEW_THEME="$theme" PREVIEW_SCREEN="$screen" PREVIEW_FONT=1 \
    bash "$root/scripts/test-browser-preview-mgba.sh"
  screenshot=$(find "$out" -maxdepth 1 -name 'browser-preview*.png' -print -quit)
  test -n "$screenshot"
  capture="$out/load-popup-theme-$theme-screen-$screen.png"
  cp "$screenshot" "$capture"
  python3 - "$capture" "$root/tests" "$theme" "$screen" <<'PY'
from pathlib import Path
import sys

sys.path.insert(0, sys.argv[2])
from png_reader import read_rgb_png

path = Path(sys.argv[1])
theme = int(sys.argv[3])
screen = int(sys.argv[4])
width, height, rows = read_rgb_png(path)
if (width, height) != (240, 160):
    raise SystemExit("Expected a 240x160 production ROM-popup screenshot")

fill = (0, 0, 0) if theme == 6 else (255, 255, 255)
letter = (255, 255, 255) if theme == 6 else (0, 0, 0)
fill_count = 0
letter_count = 0
for dy in range(-6, 7):
    row = abs(dy)
    span = 16 - (16 * row + 3) // 6
    span &= ~1
    span = max(span, 2)
    y = 28 + dy
    for left, right in ((22 - span, 22), (218, 218 + span)):
        for x in range(left, right):
            pixel = tuple(rows[y][x * 3:x * 3 + 3])
            if pixel == fill:
                fill_count += 1
            elif pixel == letter:
                letter_count += 1
            else:
                raise SystemExit(f"Theme {theme}: arrow mask has unexpected pixel {pixel} at ({x},{y})")

for x, y in ((6, 28), (21, 22), (233, 28), (218, 22)):
    if tuple(rows[y][x * 3:x * 3 + 3]) != fill:
        raise SystemExit(f"Theme {theme}: wrong arrow fill at ({x},{y})")
if fill_count < 150 or letter_count < 12:
    raise SystemExit(f"Theme {theme}: missing solid arrows or inverse L/R glyphs")

print(f"Theme {theme}, screen {screen}: screenshot confirms compact arrows, inverse glyphs and panel-safe bounds ({path})")
PY
done
done
