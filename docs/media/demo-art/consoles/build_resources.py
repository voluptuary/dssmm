#!/usr/bin/env python3
"""Build the committed console showcase art set from generator output.

Usage: python3 build_resources.py <generator-out-dir>

Reads <out>/boxart/<console>_<slug>.png and <out>/titles/<console>_<slug>.png
(produced by scripts/game-art-gen.py), copies them here as
<console>/<slug>-box.png and <console>/<slug>-title.png, writes matching
DSSMM BMPs (top-down BGR555; DST1 transparency marker when any pixel is
transparent), and rewrites manifest.json from the generator's GAMES table.
"""
import importlib.util
import json
import shutil
import struct
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parents[3]


def load_generator():
    spec = importlib.util.spec_from_file_location(
        "game_art_gen", REPO / "scripts" / "game-art-gen.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write_bmp(image, path):
    """DSSMM demo-art BMP: 54-byte header, top-down BGR555, DST1 if transparent.

    Disk transparent pixels are black (0x0000), the DE convention: marked
    loaders tag them to the 0x8000 sentinel in RAM at load time.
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


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: build_resources.py <generator-out-dir>")
    src = Path(sys.argv[1])
    gen = load_generator()
    manifest = []
    for console, entries in gen.GAMES.items():
        out_dir = ROOT / console
        out_dir.mkdir(parents=True, exist_ok=True)
        for slug, line1, line2, theme, pal in entries:
            title_text = f"{line1} {line2}"
            for kind, subdir in (("box", "boxart"), ("title", "titles")):
                png_src = src / subdir / f"{console}_{slug}.png"
                if not png_src.exists():
                    raise FileNotFoundError(png_src)
                png_dst = out_dir / f"{slug}-{kind}.png"
                shutil.copy2(png_src, png_dst)
                write_bmp(Image.open(png_dst), out_dir / f"{slug}-{kind}.bmp")
            manifest.append({
                "console": console,
                "slug": slug,
                "title": title_text,
                "theme": theme,
                "palette": [list(c) for c in pal],
                "box_png": f"{console}/{slug}-box.png",
                "box_bmp": f"{console}/{slug}-box.bmp",
                "title_png": f"{console}/{slug}-title.png",
                "title_bmp": f"{console}/{slug}-title.bmp",
            })
            print("built", console, slug)
    manifest.sort(key=lambda e: (e["console"], e["slug"]))
    (ROOT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"wrote manifest.json with {len(manifest)} games")


if __name__ == "__main__":
    main()
