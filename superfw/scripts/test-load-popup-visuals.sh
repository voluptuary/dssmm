#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="${PREVIEW_OUTPUT:-$root/build/mgba}"

if (( $# == 0 )); then set -- 6 7; fi
for theme in "$@"; do
for screen in 4 5 6; do
  PREVIEW_THEME="$theme" PREVIEW_SCREEN="$screen" PREVIEW_FONT=1 PREVIEW_WAIT_POPUP=1 \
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
letter_pixels = [[], []]
widths = (4, 8, 12, 16, 18, 20, 20, 18, 16, 12, 8, 4)
arrow_pixels = set()
for row, span in enumerate(widths):
    y = 25 + row
    for side, (left, right) in enumerate(((27 - span, 27), (212, 212 + span))):
        for x in range(left, right):
            arrow_pixels.add((side, x, y))
            pixel = tuple(rows[y][x * 3:x * 3 + 3])
            if pixel == fill:
                fill_count += 1
            elif pixel == letter:
                letter_pixels[side].append((x, y))
            else:
                raise SystemExit(f"Theme {theme}: arrow mask has unexpected pixel {pixel} at ({x},{y})")

for x, y in ((7, 30), (26, 25), (231, 30), (212, 25)):
    if tuple(rows[y][x * 3:x * 3 + 3]) != fill:
        raise SystemExit(f"Theme {theme}: wrong arrow fill at ({x},{y})")
if min(x for _, x, _ in arrow_pixels) < 7 or max(x for _, x, _ in arrow_pixels) > 231:
    raise SystemExit(f"Theme {theme}: arrow geometry overlaps the panel frame")
if fill_count < 150 or tuple(map(len, letter_pixels)) != (11, 18):
    raise SystemExit(f"Theme {theme}: missing solid arrows or inverse L/R glyphs")
if any((min(y for _, y in pixels), max(y for _, y in pixels)) != (27, 33)
       for pixels in letter_pixels):
    raise SystemExit(f"Theme {theme}: L/R glyphs are clipped or vertically misaligned")
for side, x0 in enumerate((20, 215)):
    for y in range(27, 34):
        for x in range(x0, x0 + 5):
            if (side, x, y) not in arrow_pixels:
                raise SystemExit(f"Theme {theme}: arrow does not surround its L/R glyph at ({x},{y})")
            pixel = tuple(rows[y][x * 3:x * 3 + 3])
            if pixel not in (fill, letter):
                raise SystemExit(f"Theme {theme}: missing arrow fill behind glyph at ({x},{y})")
print(f"Theme {theme}, screen {screen}: screenshot confirms compact arrows, inverse glyphs and panel-safe bounds ({path})")
PY
done
done
