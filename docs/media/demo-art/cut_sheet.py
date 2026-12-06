#!/usr/bin/env python3
"""Cut paired Box/Title art out of the media/*-sheet.png composites.

Each sheet (owner-supplied composite) holds 9 fake-game pairs in a 3x3
layout on a light-gray background, each pair a portrait box front beside
a landscape title screen, with captions underneath. This script segments
the pairs by projection, keys the sheet background to transparency on
the boxes (flood fill from the crop borders), fits boxes into a bounded
80x80 canvas preserving aspect, center-crops titles to 120x80, and writes
PNG plus DSSMM BMP (top-down BGR555, DST1 when transparent) per asset.
"""
import json
import struct
from collections import deque
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
OUT = Path(__file__).resolve().parent

# Row-major pairs as laid out on each sheet: (slug, title, box trade dress)
PAIRS_ART_SHEET = [
    ("astro-knight", "Astro Knight", "nes"),
    ("cyber-falcon", "Cyber Falcon", "gba"),
    ("pocket-quest", "Pocket Quest", "gb"),
    ("prism-monsters", "Prism Monsters", "gb"),
    ("sonic-bolt", "Sonic Bolt", "gba"),
    ("pocket-brawler", "Pocket Brawler", "ngpc"),
    ("bonk-world", "Bonk World", "tg16"),
    ("golden-crest", "Golden Crest", "gba"),
    ("neon-kart", "Neon Kart", "gb"),
]

PAIRS_MORE_ART = [
    ("dungeon-crest", "Dungeon Crest", "nes"),
    ("star-lance", "Star Lance", "sms"),
    ("tiny-drifter", "Tiny Drifter", "gb"),
    ("chroma-blade", "Chroma Blade", "gbc"),
    ("iron-fleet", "Iron Fleet", "gg"),
    ("card-legends", "Card Legends", "gba"),
    ("blazing-core", "Blazing Core", "tg16"),
    ("mech-tactics", "Mech Tactics", "gba"),
    ("turbo-rally", "Turbo Rally", "nes"),
]

SHEETS = [
    ("art-sheet.png", PAIRS_ART_SHEET),
    ("more-art.png", PAIRS_MORE_ART),
]


# Brand lettering on the source sheet (fractions of the title crop) that
# must not ship: each rect is filled with the surrounding background color.
TITLE_SCRUBS = {
    "bonk-world": [(0.18, 0.76, 0.85, 0.96)],      # HUDSON logo
    "golden-crest": [(0.20, 0.86, 0.82, 0.99)],    # Nintendo credit line
    "neon-kart": [(0.04, 0.84, 0.96, 0.99)],       # Nintendo credit line
    "sonic-bolt": [(0.30, 0.84, 0.70, 1.00)],      # SEGA credit line
    "prism-monsters": [(0.08, 0.88, 0.94, 0.99)],  # Nintendo credit line
    "pocket-brawler": [(0.26, 0.66, 0.84, 1.00)],  # SNK lettering
}


# Titles whose scrubbed credit strip would show as a bar: crop the bottom
# of the title crop off instead and stretch the remainder to fill 120x80.
TITLE_CROP_BOTTOM = {
    "neon-kart": 0.84,
    "prism-monsters": 0.88,
    "golden-crest": 0.86,
}


# Boxes whose left console banner is solid white artwork: never key the
# left band, or the banner turns into transparent (black on disk) holes.
PROTECT_BANNER_LEFT = {
    "chroma-blade": 0.24,
    "mech-tactics": 0.24,
    "card-legends": 0.24,
}


# Boxes whose bottom-right diagonal corner is a white banner: protect the
# corner triangle (x/w + y/h past the threshold) from keying as well.
PROTECT_CORNER_BR = {
    "chroma-blade": 1.60,
}


def scrub_rects(image, slug):
    rects = TITLE_SCRUBS.get(slug)
    if not rects:
        return image
    from collections import Counter

    out = image.copy()
    w, h = out.size
    px = out.load()
    for fx0, fy0, fx1, fy1 in rects:
        x0, y0 = int(fx0 * w), int(fy0 * h)
        x1, y1 = min(w - 1, int(fx1 * w)), min(h - 1, int(fy1 * h))
        # Fill from the background just outside the rect corners; edge rows
        # can run through neighboring artwork or lettering. Rects that
        # touch the crop bottom take their color from the bottom corners
        # (the local background there), and vice versa for the top.
        if y1 >= h - 3:
            corners = ((x0 - 3, h - 3), (x1 + 1, h - 3))
        elif y0 <= 2:
            corners = ((x0 - 3, y0 - 3), (x1 + 1, y0 - 3))
        else:
            corners = ((x0 - 3, y0 - 3), (x1 + 1, y0 - 3), (x0 - 3, y1 + 1), (x1 + 1, y1 + 1))
        samples = []
        for cx0, cy0 in corners:
            for yy in range(max(0, cy0), min(h, cy0 + 3)):
                for xx in range(max(0, cx0), min(w, cx0 + 3)):
                    samples.append(px[xx, yy])
        fill = Counter(samples).most_common(1)[0][0]
        for yy in range(y0, y1 + 1):
            for xx in range(x0, x1 + 1):
                px[xx, yy] = fill
    return out


def bands(flags, bridge):
    out, start, gap = [], None, 0
    for i, flag in enumerate(flags):
        if flag:
            if start is None:
                start = i
            gap = 0
        elif start is not None:
            gap += 1
            if gap > bridge:
                out.append((start, i - gap))
                start = None
                gap = 0
    if start is not None:
        out.append((start, len(flags) - 1))
    return out


def segment(image, expected):
    """Return nine (box_bbox, title_bbox) pairs in sheet coordinates."""
    width, height = image.size
    bg = image.getpixel((2, 2))
    px = image.load()

    def is_fg(x, y):
        r, g, b = px[x, y]
        return max(abs(r - bg[0]), abs(g - bg[1]), abs(b - bg[2])) > 28

    rows = [any(is_fg(x, y) for x in range(width)) for y in range(height)]
    row_bands = [(a, b) for a, b in bands(rows, 4) if b - a + 1 > 60]
    assert len(row_bands) == 3, row_bands
    pairs = []
    for ry0, ry1 in row_bands:
        cols = [any(is_fg(x, y) for y in range(ry0, ry1 + 1)) for x in range(width)]
        groups = [(a, b) for a, b in bands(cols, 6) if b - a + 1 > 40]
        assert len(groups) == 6, groups
        cells = []
        for gx0, gx1 in groups:
            xs = [x for x in range(gx0, gx1 + 1) for y in range(ry0, ry1 + 1) if is_fg(x, y)]
            ys = [y for y in range(ry0, ry1 + 1) for x in range(gx0, gx1 + 1) if is_fg(x, y)]
            cells.append((min(xs), min(ys), max(xs), max(ys)))
        for k in range(3):
            box, title = cells[2 * k], cells[2 * k + 1]
            bw, bh = box[2] - box[0] + 1, box[3] - box[1] + 1
            tw, th = title[2] - title[0] + 1, title[3] - title[1] + 1
            assert bw / bh < 1.05 and tw / th > 1.2, (box, title)
            pairs.append((box, title))
    assert len(pairs) == expected, (len(pairs), expected)
    return bg, pairs


def key_background(image, bg, protect_left=0, protect_corner_br=None):
    """Key sheet background and pale frame bars to transparency.

    Near-exact sheet-gray pixels connected to the borders are keyed at any
    depth; light frame bars (all channels >= 200) are keyed only within
    14px of the border so intentional white backgrounds deeper inside the
    artwork survive. Boxes with a white diagonal corner banner pass
    protect_corner_br (an x/w + y/h threshold) so that corner is likewise
    never keyed. A perimeter pass then keys light pixels (all channels
    >= 185) within the outer 5px directly, because a 1-2px pale frame just
    inside the edge is often cut off from the flood by the box's dark
    outline. Columns left of protect_left (a solid white console banner,
    e.g. GAME BOY ADVANCE) are never keyed.
    """
    rgba = image.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    seen = [[False] * w for _ in range(h)]
    queue = deque()
    for x in range(w):
        queue.append((x, 0, 0))
        queue.append((x, h - 1, 0))
    for y in range(h):
        queue.append((0, y, 0))
        queue.append((w - 1, y, 0))
    while queue:
        x, y, depth = queue.popleft()
        if seen[y][x]:
            continue
        seen[y][x] = True
        if x < protect_left:
            continue
        if protect_corner_br is not None and x / w + y / h >= protect_corner_br:
            continue
        r, g, b, a = px[x, y]
        sheet_bg = max(abs(r - bg[0]), abs(g - bg[1]), abs(b - bg[2])) <= 12
        light_bar = (depth <= 5 and min(r, g, b) >= 185) or (depth <= 14 and min(r, g, b) >= 200)
        if not (sheet_bg or light_bar):
            continue
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx]:
                queue.append((nx, ny, depth + 1))
    for y in range(h):
        for x in range(protect_left, w):
            if protect_corner_br is not None and x / w + y / h >= protect_corner_br:
                continue
            if min(x, y, w - 1 - x, h - 1 - y) > 5:
                continue
            r, g, b, a = px[x, y]
            if a > 128 and min(r, g, b) >= 185:
                px[x, y] = (0, 0, 0, 0)
    return rgba


def resize_premultiplied(image, size):
    """Resize an RGBA image without transparent-pixel colour bleed.

    PIL resizes channels independently, so the RGB stored under keyed
    (transparent) pixels bleeds into the fitted edge as a pale halo.
    Resizing premultiplied colours avoids that frame entirely.
    """
    rgba = image.convert("RGBA")
    premultiplied = bytearray()
    for r, g, b, a in rgba.getdata():
        premultiplied += bytes((r * a // 255, g * a // 255, b * a // 255, a))
    pm_image = Image.frombytes("RGBA", rgba.size, bytes(premultiplied))
    resized = pm_image.resize(size, Image.Resampling.LANCZOS)
    straight = bytearray()
    for r, g, b, a in resized.getdata():
        if a == 0:
            straight += bytes((0, 0, 0, 0))
        else:
            straight += bytes((min(255, r * 255 // a), min(255, g * 255 // a), min(255, b * 255 // a), a))
    return Image.frombytes("RGBA", size, bytes(straight))

def crop_fill(image, width, height):
    src_w, src_h = image.size
    scale = max(width / src_w, height / src_h)
    new_w = max(width, round(src_w * scale))
    new_h = max(height, round(src_h * scale))
    resized = image.resize((new_w, new_h), Image.Resampling.LANCZOS)
    left = (new_w - width) // 2
    top = (new_h - height) // 2
    return resized.crop((left, top, left + width, top + height))


def write_bmp(image, path):
    """DSSMM demo-art BMP: top-down BGR555, DST1 marker when transparent.

    Disk transparent pixels are black (0x0000), the DE convention; marked
    loaders tag them to the 0x8000 sentinel in RAM.
    """
    width, height = image.size
    pixels = image.convert("RGBA")
    transparent = any(p[3] < 128 for p in pixels.getdata())
    body = bytearray()
    for r, g, b, a in pixels.getdata():
        body += struct.pack("<H", 0x0000 if a < 128 else ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3))
    marker = b"DST1" if transparent else bytes(4)
    header = struct.pack("<2sI4sI", b"BM", 54 + len(body), marker, 54)
    header += struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 16, 0, len(body), 0, 0, 0, 0)
    path.write_bytes(header + body)


def trim_uniform_edges(image, max_frac=0.65):
    """Crop near-uniform edge rows/cols (pale bars), up to max_frac each way."""
    from collections import Counter

    img = image.convert("RGB")
    orig_w, orig_h = img.size
    while True:
        w, h = img.size
        if w < 8 or h < 8:
            return img
        px = img.load()

        def uniform(colors):
            return Counter(colors).most_common(1)[0][1] >= 0.80 * len(colors)

        changed = False
        if w > orig_w * (1 - max_frac) and uniform([px[0, y] for y in range(h)]):
            img = img.crop((1, 0, w, h)); changed = True; w, h = img.size; px = img.load()
        if w > orig_w * (1 - max_frac) and uniform([px[w - 1, y] for y in range(h)]):
            img = img.crop((0, 0, w - 1, h)); changed = True; w, h = img.size; px = img.load()
        if h > orig_h * (1 - max_frac) and uniform([px[x, 0] for x in range(w)]):
            img = img.crop((0, 1, w, h)); changed = True; w, h = img.size; px = img.load()
        if h > orig_h * (1 - max_frac) and uniform([px[x, h - 1] for x in range(w)]):
            img = img.crop((0, 0, w, h - 1)); changed = True
        if not changed:
            return img


def main():
    manifest = []
    for sheet_name, pairs_meta in SHEETS:
        image = Image.open(ROOT / "media" / sheet_name).convert("RGB")
        bg, pairs = segment(image, len(pairs_meta))
        for (slug, title, dress), (box_bbox, title_bbox) in zip(pairs_meta, pairs):
            if slug == "pocket-brawler":
                continue  # owner removed this pair from the set
            box_crop = image.crop((box_bbox[0], box_bbox[1], box_bbox[2] + 1, box_bbox[3] + 1))
            protect_left = int(PROTECT_BANNER_LEFT.get(slug, 0.0) * box_crop.width)
            box_keyed = key_background(
                box_crop, bg, protect_left, PROTECT_CORNER_BR.get(slug))
            alpha_bbox = box_keyed.getchannel("A").getbbox()
            if alpha_bbox:
                box_keyed = box_keyed.crop(alpha_bbox)
            scale = min(80 / box_keyed.width, 80 / box_keyed.height)
            fitted = resize_premultiplied(
                box_keyed,
                (max(1, round(box_keyed.width * scale)), max(1, round(box_keyed.height * scale))))
            box_canvas = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
            box_canvas.alpha_composite(fitted, ((80 - fitted.width) // 2, (80 - fitted.height) // 2))

            title_crop = image.crop((title_bbox[0], title_bbox[1], title_bbox[2] + 1, title_bbox[3] + 1))
            if slug in TITLE_CROP_BOTTOM:
                top = title_crop.crop((0, 0, title_crop.width, int(TITLE_CROP_BOTTOM[slug] * title_crop.height)))
                top = trim_uniform_edges(top)
                title_img = top.resize((120, 80), Image.Resampling.LANCZOS).convert("RGBA")
            else:
                title_crop = scrub_rects(title_crop, slug)
                title_crop = trim_uniform_edges(title_crop)
                title_img = title_crop.resize((120, 80), Image.Resampling.LANCZOS).convert("RGBA")

            box_png = OUT / f"{slug}-box.png"
            title_png = OUT / f"{slug}-title.png"
            box_canvas.save(box_png)
            title_img.save(title_png)
            write_bmp(box_canvas, OUT / f"{slug}-box.bmp")
            write_bmp(title_img, OUT / f"{slug}-title.bmp")
            manifest.append({
                "slug": slug, "title": title, "box_trade_dress": dress, "sheet": sheet_name,
                "source_box_bbox": list(box_bbox), "source_title_bbox": list(title_bbox),
                "box_png": f"{slug}-box.png", "box_bmp": f"{slug}-box.bmp",
                "title_png": f"{slug}-title.png", "title_bmp": f"{slug}-title.bmp",
            })
            print("cut", slug)
    (OUT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"wrote {len(manifest)} pairs to {OUT}")


if __name__ == "__main__":
    main()
