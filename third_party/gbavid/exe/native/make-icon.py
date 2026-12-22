#!/usr/bin/env python3
"""Generate app.ico for the AGV Encoder (native C build):
dark rounded square, white play triangle, gold AGV letters."""
import sys
from PIL import Image, ImageDraw, ImageFont

S = 256
im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
d.rounded_rectangle([4, 4, S - 5, S - 5], radius=36,
                    fill=(29, 39, 51, 255), outline=(212, 175, 55, 255), width=6)
# film-strip holes along both edges
for hx in (14, 222):
    for i in range(4):
        y = 34 + i * 58
        d.rounded_rectangle([hx, y, hx + 20, y + 28], radius=6, fill=(240, 240, 240, 255))
# play triangle (small, centered between the holes, raised above the text)
d.polygon([(96, 62), (96, 158), (182, 110)], fill=(255, 255, 255, 255))
# AGV letters at the bottom
try:
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 54)
except Exception:
    font = ImageFont.load_default()
d.text((128, 210), "AGV", font=font, fill=(212, 175, 55, 255), anchor="mm")

out = sys.argv[1] if len(sys.argv) > 1 else "app.ico"
im.save(out, format="ICO",
        sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (16, 16)])
print("wrote", out)
