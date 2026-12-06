#!/usr/bin/env python3
"""Prepare the customized SD card for the scenario-20 scene-walk capture.

Copies the `--box --favorites` fixture card built by build-air-mgba.py and:
- replaces the solid-color fixture thumbnails with the tracked demo artwork
  in docs/media/demo-art, converted to the BMP form the AIR renderer reads
  (BGR555 rows, height -80, DST1 only when a pixel is transparent),
- writes a Boot to Start settings file with an explicit View mode, and
- seeds three favourites (Recents come from the fixture RECENT.TXT).

Artwork is mapped for both lookup styles: mirrored paths under
SYSTEM/IMGS{,2}/ROMS and game-code fallback paths (ARFX/ZBFX) used by the
SD browser and the synthetic NOR catalog.
"""
import argparse
import shutil
import struct
import subprocess
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PROJECT = Path(__file__).resolve().parents[1]
MIRROR_TITLE = "Z Mirrored Game " + "Artwork " * 14 + "Title"


def write_bmp(art_dir, out_dir, name, style):
    image = Image.open(art_dir / f"{name}-{style}.png").convert("RGBA")
    width = 120 if style == "title" else 80
    assert image.size == (width, 80), (name, style, image.size)
    pixels = bytearray()
    transparent = False
    for red, green, blue, alpha in image.getdata():
        if alpha < 128:
            transparent = True
            value = 0x8000
        else:
            value = (red >> 3) | ((green >> 3) << 5) | ((blue >> 3) << 10)
        pixels += struct.pack("<H", value)
    marker = b"DST1" if transparent else bytes(4)
    header = struct.pack("<2sI4sI", b"BM", 54 + len(pixels), marker, 54)
    header += struct.pack("<IiiHHIIiiII", 40, width, -80, 1, 16, 0,
                          len(pixels), 0, 0, 0, 0)
    path = out_dir / f"{name}-{style}.bmp"
    path.write_bytes(header + pixels)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", type=Path,
                        default=PROJECT / "build-mgba/fixture-sd.img",
                        help="fixture card from build-air-mgba.py --box --favorites")
    parser.add_argument("--out", type=Path, required=True, help="customized card image to write")
    parser.add_argument("--art-dir", type=Path, default=ROOT / "docs/media/demo-art")
    parser.add_argument("--work", type=Path, default=None,
                        help="directory for converted BMPs (default: alongside --out)")
    args = parser.parse_args()
    work = args.work or (args.out.parent / (args.out.stem + "-art"))
    work.mkdir(parents=True, exist_ok=True)
    shutil.copy2(args.base, args.out)
    card = args.out
    arts = {(name, style): write_bmp(args.art_dir, work, name, style)
            for name in ("moonlit", "sunset", "skybound", "starlight", "mossy")
            for style in ("title", "box")}
    copies = [
        ("moonlit", "title", "::/SYSTEM/IMGS/A/R/ARFX.bmp"),
        ("moonlit", "title", "::/SYSTEM/IMGS/AIRTEST.bmp"),
        ("moonlit", "box", "::/SYSTEM/IMGS2/A/R/ARFX.bmp"),
        ("sunset", "title", "::/IMGS/Z/B/ZBFX.bmp"),
        ("sunset", "title", "::/SYSTEM/IMGS/ROMS/ZZLEGACY.bmp"),
        ("sunset", "title", "::/SYSTEM/IMGS/ZZLEGACY.bmp"),
        ("sunset", "box", "::/SYSTEM/IMGS2/Z/B/ZBFX.bmp"),
        ("sunset", "box", "::/SYSTEM/IMGS2/ROMS/ZZLEGACY.bmp"),
        ("skybound", "title", "::/SYSTEM/IMGS/ROMS/PROBE.bmp"),
        ("skybound", "box", "::/SYSTEM/IMGS2/ROMS/PROBE.bmp"),
        ("starlight", "title", "::/SYSTEM/IMGS/ROMS/AARDVARK.bmp"),
        ("starlight", "title", "::/SYSTEM/IMGS/ROMS/ZZFALL.bmp"),
        ("starlight", "box", "::/SYSTEM/IMGS2/ROMS/AARDVARK.bmp"),
        ("starlight", "box", "::/SYSTEM/IMGS2/ROMS/ZZFALL.bmp"),
        ("mossy", "title", f"::/SYSTEM/IMGS/ROMS/{MIRROR_TITLE}.bmp"),
        ("mossy", "box", f"::/SYSTEM/IMGS2/ROMS/{MIRROR_TITLE}.bmp"),
    ]
    for name, style, dest in copies:
        subprocess.run(["mcopy", "-o", "-i", str(card), str(arts[(name, style)]), dest],
                       check=True)
    settings = work / "SETTINGS.TXT"
    settings.write_bytes(b"Boot to = Start\r\nTheme = DSSMM\r\nColour = Default\r\n"
                         b"Thumbnails = Box\r\nView mode = List + art\r\n"
                         b"Clock format = 24h\r\nHide system files = Off\r\n")
    subprocess.run(["mcopy", "-o", "-i", str(card), str(settings),
                    "::/SYSTEM/SETTINGS.TXT"], check=True)
    favourite = work / "FAVOURITE.TXT"
    favourite.write_bytes(b"/ROMS/PROBE.NES\r\n/AIRTEST.GBA\r\n/ROMS/ZZLEGACY.GBA\r\n")
    subprocess.run(["mcopy", "-o", "-i", str(card), str(favourite),
                    "::/SYSTEM/FAVOURITE.TXT"], check=True)
    print(card, card.stat().st_size)


if __name__ == "__main__":
    main()
