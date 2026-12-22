#!/usr/bin/env python3
"""Generate the GBAmp3 Re-encoder app icon (app.ico + preview).

Pixel art drawn on a 32x32 grid: a CD on the left whose right edge
dissolves into scattered pixels that reform into a GBA console on
the right (screen showing a music note, D-pad, A/B buttons).
The ICO carries 16/32/48/256 sizes (nearest-neighbour scales of the
32x32 art, so the pixel look is consistent at every size).

Run: python3 make-icon.py   (writes app.ico next to this script)
"""

import colorsys
import math
import os

from PIL import Image, ImageDraw

S = 32
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
px = img.load()


def setp(x, y, rgb):
    if 0 <= x < S and 0 <= y < S:
        px[x, y] = rgb + (255,)


# --- CD -----------------------------------------------------------------
cx, cy, rad = 10.0, 13.0, 8.0
silver = (198, 202, 212)
for y in range(S):
    for x in range(S):
        dx, dy = x - cx, y - cy
        r = math.hypot(dx, dy)
        if r > rad:
            continue
        if r < 2.2:
            setp(x, y, (232, 234, 240) if r >= 1.2 else (150, 154, 166))
            continue
        if r > 7.3:
            setp(x, y, (105, 110, 126))  # edge outline
            continue
        # rainbow sheen: hue by angle, blended toward silver
        hue = (math.atan2(dy, dx) / (2 * math.pi) + 0.5) % 1.0
        rr, gg, bb = colorsys.hsv_to_rgb(hue, 0.45, 0.95)
        rain = (int(rr * 255), int(gg * 255), int(bb * 255))
        blend = tuple(int(a * 0.45 + b * 0.55) for a, b in zip(rain, silver))
        setp(x, y, blend)

# --- dissolving pixels between disc and console -------------------------
dissolve = [
    (19, 6, silver), (20, 8, (170, 210, 235)), (19, 9, silver),
    (21, 10, (240, 200, 120)), (20, 12, silver), (22, 11, (170, 230, 170)),
    (19, 14, (235, 170, 170)), (21, 15, silver), (22, 17, (170, 200, 240)),
    (23, 13, (240, 220, 150)), (24, 16, silver),
]
for x, y, c in dissolve:
    setp(x, y, c)

# --- GBA console ---------------------------------------------------------
body = (106, 90, 205)
body_dark = (66, 54, 150)
body_hi = (138, 122, 228)
x0, y0, x1, y1 = 16, 12, 30, 24
for y in range(y0, y1 + 1):
    for x in range(x0, x1 + 1):
        if (x in (x0, x1) and y in (y0, y1)) or (x in (x0 + 1, x1 - 1) and y in (y0, y1)):
            continue  # rounded corners
        c = body_dark if x in (x0, x1) or y == y1 else body
        if y == y0 + 1 and x0 < x < x1:
            c = body_hi
        setp(x, y, c)

# screen
sx0, sy0, sx1, sy1 = 19, 14, 27, 19
for y in range(sy0, sy1 + 1):
    for x in range(sx0, sx1 + 1):
        setp(x, y, (13, 42, 44))
for y in range(sy0 + 1, sy1):
    for x in range(sx0 + 1, sx1):
        setp(x, y, (24, 96, 92))
# music note on screen (bright green-yellow)
note = (196, 242, 110)
for x, y in [(25, 15), (25, 16), (24, 16), (24, 17), (24, 18),
             (22, 18), (23, 18), (22, 19), (23, 19)]:
    setp(x, y, note)

# D-pad (plus shape, lower left of console face)
dpad = (42, 42, 54)
for x, y in [(19, 21), (20, 21), (21, 21), (20, 20), (20, 22)]:
    setp(x, y, dpad)
# A/B buttons (lower right)
for x, y in [(28, 21), (29, 21), (28, 22), (29, 22)]:
    setp(x, y, (220, 60, 70))       # A (red)
for x, y in [(26, 22), (27, 22), (26, 23), (27, 23)]:
    setp(x, y, (245, 200, 60))      # B (yellow)
# Start/Select pills (bottom centre)
for x in (23, 24):
    setp(x, 23, (60, 56, 120))

here = os.path.dirname(os.path.abspath(__file__))
img.save(os.path.join(here, "preview.png"))
img.save(
    os.path.join(here, "app.ico"),
    format="ICO",
    sizes=[(16, 16), (32, 32), (48, 48), (256, 256)],
)
print("wrote app.ico and preview.png")
