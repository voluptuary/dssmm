#!/usr/bin/env python3
"""Cut paired Box/Title art out of the media/game-sheet-*.jpeg composites.

Each sheet (owner-supplied composite, black background) holds 9
fake-game pairs in a 3x3 layout, each pair a portrait box front
beside a landscape title screen. This script segments the pairs by
projection, fits boxes into an 80x80 canvas preserving aspect
(transparent DST1 padding only -- image content is never keyed, so
dark artwork stays opaque), fits titles into 240x160 preserving
aspect with edge-colour padding (no transparency), and writes PNG
plus DSSMM BMP (top-down BGR555, DST1 when transparent) per asset.
"""
import json
import struct
from collections import Counter
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
OUT = Path(__file__).resolve().parent

# Row-major pairs as laid out on each sheet: (slug, title, box trade dress)
PAIRS_SHEET_1 = [
    ("tiny-digger", "Tiny Digger", "gb"),
    ("dino-splash", "Dino Splash", "gbc"),
    ("solar-knight", "Solar Knight", "gba"),
    ("cyber-fox", "Cyber Fox", "gg"),
    ("space-marauder", "Space Marauder", "sms"),
    ("cyber-shogun", "Cyber Shogun", "tg16"),
    ("punch-fest", "Punch Fest", "ngpc"),
    ("dungeon-delver", "Dungeon Delver", "nes"),
    ("meteor-patrol", "Meteor Patrol", "a26"),
]

PAIRS_SHEET_2 = [
    ("clockwork-beetle", "Clockwork Beetle", "gb"),
    ("pirate-cat", "Pirate Cat", "gbc"),
    ("aether-wing", "Aether Wing", "gba"),
    ("thunder-shark", "Thunder Shark", "gg"),
    ("jungle-quest", "Jungle Quest", "sms"),
    ("star-striker", "Star Striker", "tg16"),
    ("street-hoops", "Street Hoops", "ngpc"),
    ("wizards-tower", "Wizard's Tower", "nes"),
    ("canyon-runner", "Canyon Runner", "a26"),
]

PAIRS_SHEET_3 = [
    ("frost-rabbit", "Frost Rabbit", "gb"),
    ("star-bug", "Star Bug", "gbc"),
    ("phantom-thief", "Phantom Thief", "gba"),
    ("laser-tiger", "Laser Tiger", "gg"),
    ("deep-sea-diver", "Deep Sea Diver", "sms"),
    ("metal-wing", "Metal Wing", "tg16"),
    ("mini-brawl", "Mini Brawl", "ngpc"),
    ("shadow-ninja", "Shadow Ninja", "nes"),
    ("asteroid-shield", "Asteroid Shield", "a26"),
]

PAIRS_SHEET_4 = [
    ("sprout-botany-lab", "Sprout: Botany Lab", "gb"),
    ("cyber-beat", "Cyber Beat", "gbc"),
    ("clockwork-tactics", "Clockwork Tactics", "gba"),
    ("rad-surf", "Rad Surf", "gg"),
    ("caveman-pinball", "Caveman Pinball", "sms"),
    ("haunted-manor", "Haunted Manor", "tg16"),
    ("pocket-links", "Pocket Links", "ngpc"),
    ("wasteland-racer", "Wasteland Racer", "nes"),
    ("deep-sea-salvage", "Deep Sea Salvage", "a26"),
]

SHEETS = [
    ("game-sheet-1.jpeg", PAIRS_SHEET_1),
    ("game-sheet-2.jpeg", PAIRS_SHEET_2),
    ("game-sheet-3.jpeg", PAIRS_SHEET_3),
    ("game-sheet-4.jpeg", PAIRS_SHEET_4),
]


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
    row_bands = [(a, b) for a, b in bands(rows, 24) if b - a + 1 > 60]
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


def resize_premultiplied(image, size):
    """Resize an RGBA image without transparent-pixel colour bleed."""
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


def fit_box(image):
    """Fit an opaque box crop into an 80x80 transparent DST1 canvas.

    No content keying: every source pixel stays opaque (dark artwork
    included); only the letterbox padding is transparent.
    """
    rgba = image.convert("RGBA")
    scale = min(80 / rgba.width, 80 / rgba.height)
    fitted = resize_premultiplied(
        rgba, (max(1, round(rgba.width * scale)), max(1, round(rgba.height * scale))))
    canvas = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
    canvas.alpha_composite(fitted, ((80 - fitted.width) // 2, (80 - fitted.height) // 2))
    return canvas


def fit_title(image):
    """Fit a title crop into 240x160 preserving aspect, opaque padding.

    Padding bands are filled with the crop's most common border colour
    (edge colour), never transparency.
    """
    src = image.convert("RGB")
    scale = min(240 / src.width, 160 / src.height)
    fitted = src.resize((max(1, round(src.width * scale)), max(1, round(src.height * scale))),
                         Image.Resampling.LANCZOS)
    if fitted.size == (240, 160):
        return fitted.convert("RGBA")
    border = []
    px = fitted.load()
    w, h = fitted.size
    for x in range(w):
        border.append(px[x, 0]); border.append(px[x, h - 1])
    for y in range(h):
        border.append(px[0, y]); border.append(px[w - 1, y])
    fill = Counter(border).most_common(1)[0][0]
    canvas = Image.new("RGB", (240, 160), fill)
    canvas.paste(fitted, ((240 - w) // 2, (160 - h) // 2))
    return canvas.convert("RGBA")


def write_bmp(image, path):
    """DSSMM demo-art BMP: top-down BGR555, DST1 marker when transparent.

    Disk transparent pixels are 0x0000 (loaders tag them to the 0x8000
    RAM sentinel). Opaque pixels store plain BGR555 (bit 15 clear);
    opaque pure black is clamped to 0x0001 so dark artwork is never
    mistaken for transparency by the tagging pass.
    """
    width, height = image.size
    pixels = image.convert("RGBA")
    transparent = any(p[3] < 128 for p in pixels.getdata())
    body = bytearray()
    for r, g, b, a in pixels.getdata():
        if a < 128:
            body += struct.pack("<H", 0x0000)
        else:
            v = ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
            body += struct.pack("<H", v if v else 0x0001)
    marker = b"DST1" if transparent else bytes(4)
    header = struct.pack("<2sI4sI", b"BM", 54 + len(body), marker, 54)
    header += struct.pack("<IiiHHIIiiII", 40, width, -height, 1, 16, 0, len(body), 0, 0, 0, 0)
    path.write_bytes(header + body)


def main():
    manifest = []
    for sheet_name, pairs_meta in SHEETS:
        image = Image.open(ROOT / "media" / sheet_name).convert("RGB")
        _bg, pairs = segment(image, len(pairs_meta))
        for (slug, title, dress), (box_bbox, title_bbox) in zip(pairs_meta, pairs):
            box_crop = image.crop((box_bbox[0], box_bbox[1], box_bbox[2] + 1, box_bbox[3] + 1))
            box_canvas = fit_box(box_crop)

            title_crop = image.crop((title_bbox[0], title_bbox[1], title_bbox[2] + 1, title_bbox[3] + 1))
            title_img = fit_title(title_crop)

            box_canvas.save(OUT / f"{slug}-box.png")
            title_img.save(OUT / f"{slug}-title.png")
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
