#!/usr/bin/env python3
"""Prepare the customized SD card for the scenario-20 scene-walk capture.

Copies the `--box --favorites` fixture card built by build-air-mgba.py and:
- installs retail-style showcase art cut from the owner sheets
  (flat docs/media/demo-art/ BMP pairs; Box art has transparent
  margins via the DST1 method; 240x160 Title masters are downscaled
  to the firmware's 120x80 title size when staged) into the mirrored
  TITLE/BOX artwork paths the SD browser and the synthetic NOR
  catalog look up,
- adds extra showcase ROMs so the browser and carousel tours have
  more distinct titles to centre and preview,
- writes a Boot to Start settings file with an explicit View mode, and
- seeds three favourites (Recents come from the fixture RECENT.TXT).
"""
import argparse
import shutil
import struct
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT = Path(__file__).resolve().parents[1]
CONSOLES = ROOT / "docs" / "media" / "demo-art"
MIRROR_TITLE = "Z Mirrored Game " + "Artwork " * 14 + "Title"

# (console-art BMP relative to consoles/, fixture destination)
COPIES = [
    ("tiny-digger-title.bmp", "::/SYSTEM/IMGS/A/R/ARFX.bmp"),
    ("tiny-digger-box.bmp", "::/SYSTEM/IMGS2/A/R/ARFX.bmp"),
    ("tiny-digger-title.bmp", "::/SYSTEM/IMGS/AIRTEST.bmp"),
    ("dino-splash-title.bmp", "::/IMGS/Z/B/ZBFX.bmp"),
    ("dino-splash-title.bmp", "::/SYSTEM/IMGS/ROMS/ZZLEGACY.bmp"),
    ("dino-splash-title.bmp", "::/SYSTEM/IMGS/ZZLEGACY.bmp"),
    ("dino-splash-box.bmp", "::/SYSTEM/IMGS2/Z/B/ZBFX.bmp"),
    ("dino-splash-box.bmp", "::/SYSTEM/IMGS2/ROMS/ZZLEGACY.bmp"),
    ("solar-knight-title.bmp", "::/SYSTEM/IMGS/ROMS/PROBE.bmp"),
    ("solar-knight-box.bmp", "::/SYSTEM/IMGS2/ROMS/PROBE.bmp"),
    ("cyber-fox-title.bmp", "::/SYSTEM/IMGS/ROMS/AARDVARK.bmp"),
    ("cyber-fox-box.bmp", "::/SYSTEM/IMGS2/ROMS/AARDVARK.bmp"),
    ("space-marauder-title.bmp", f"::/SYSTEM/IMGS/ROMS/{MIRROR_TITLE}.bmp"),
    ("space-marauder-box.bmp", f"::/SYSTEM/IMGS2/ROMS/{MIRROR_TITLE}.bmp"),
    ("cyber-shogun-title.bmp", "::/SYSTEM/IMGS/ROMS/BONK.bmp"),
    ("cyber-shogun-box.bmp", "::/SYSTEM/IMGS2/ROMS/BONK.bmp"),
    ("punch-fest-title.bmp", "::/SYSTEM/IMGS/ROMS/CYBER.bmp"),
    ("punch-fest-box.bmp", "::/SYSTEM/IMGS2/ROMS/CYBER.bmp"),
    ("dungeon-delver-title.bmp", "::/SYSTEM/IMGS/ROMS/DUNGEON.bmp"),
    ("dungeon-delver-box.bmp", "::/SYSTEM/IMGS2/ROMS/DUNGEON.bmp"),
    ("meteor-patrol-title.bmp", "::/SYSTEM/IMGS/ROMS/IRON.bmp"),
    ("meteor-patrol-box.bmp", "::/SYSTEM/IMGS2/ROMS/IRON.bmp"),
    ("clockwork-beetle-title.bmp", "::/SYSTEM/IMGS/ROMS/KART.bmp"),
    ("clockwork-beetle-box.bmp", "::/SYSTEM/IMGS2/ROMS/KART.bmp"),
    ("pirate-cat-title.bmp", "::/SYSTEM/IMGS/ROMS/STARLANCE.bmp"),
    ("pirate-cat-box.bmp", "::/SYSTEM/IMGS2/ROMS/STARLANCE.bmp"),
    ("aether-wing-title.bmp", "::/SYSTEM/IMGS/ROMS/TINY.bmp"),
    ("aether-wing-box.bmp", "::/SYSTEM/IMGS2/ROMS/TINY.bmp"),
    ("thunder-shark-title.bmp", "::/SYSTEM/IMGS/ROMS/TURBO.bmp"),
    ("thunder-shark-box.bmp", "::/SYSTEM/IMGS2/ROMS/TURBO.bmp"),
]

# Extra /ROMS entries (name, demo-art slug already mapped above) so the
# carousel side/centre previews show a wider variety of artwork.
EXTRA_ROMS = [
    "BONK.NES", "CYBER.GBA", "DUNGEON.NES", "IRON.NES",
    "KART.NES", "STARLANCE.GBA", "TINY.NES", "TURBO.GBA",
]


def stage_artwork(rel, staged):
    """Copy a demo-art BMP to the staging path.

    Title masters are 240x160; the AIR firmware reads titles at
    120x80 (TITLE_WIDTH), so downscale those when staging. Box BMPs
    are copied unchanged (80x80, DST1 transparency preserved).
    """
    src = CONSOLES / rel
    if not rel.endswith("-title.bmp"):
        shutil.copy2(src, staged)
        return
    data = src.read_bytes()
    width, height = struct.unpack_from("<ii", data, 18)
    offset = struct.unpack_from("<I", data, 10)[0]
    assert (width, height) == (240, -160), rel
    pixels = struct.unpack_from("<38400H", data, offset)
    rgb = bytearray()
    for value in pixels:
        channels = []
        for shift in (0, 5, 10):
            cell = (value >> shift) & 0x1F
            channels.append((cell << 3) | (cell >> 2))
        rgb += bytes(channels)
    from PIL import Image
    image = Image.frombytes("RGB", (240, 160), bytes(rgb)).resize(
        (120, 80), Image.Resampling.LANCZOS)
    body = bytearray()
    for r, g, b in image.getdata():
        value = ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
        body += struct.pack("<H", value if value else 1)
    header = struct.pack("<2sI4sI", b"BM", 54 + len(body), bytes(4), 54)
    header += struct.pack("<IiiHHIIiiII", 40, 120, -80, 1, 16, 0,
                          len(body), 0, 0, 0, 0)
    staged.write_bytes(header + bytes(body))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", type=Path,
                        default=PROJECT / "build-mgba/fixture-sd.img",
                        help="fixture card from build-air-mgba.py --box --favorites")
    parser.add_argument("--out", type=Path, required=True, help="customized card image to write")
    parser.add_argument("--theme", choices=("Light", "Dark", "Auto"), default="Light",
                        help="boot theme written to SETTINGS.TXT")
    parser.add_argument("--work", type=Path, default=None,
                        help="directory for staged BMPs (default: alongside --out)")
    args = parser.parse_args()
    work = args.work or (args.out.parent / (args.out.stem + "-art"))
    work.mkdir(parents=True, exist_ok=True)
    shutil.copy2(args.base, args.out)
    card = args.out
    for index, (rel, dest) in enumerate(COPIES):
        staged = work / f"art{index}.bmp"
        stage_artwork(rel, staged)
        subprocess.run(["mcopy", "-o", "-i", str(card), str(staged), dest],
                       check=True)
    # Custom folder art from the release folder-art pack, installed under
    # the complete folder names the runtime looks up in CUSTOM/ (the ROMS
    # folder uses the pack's R art, SYSTEM the S art, IMGS the I art).
    pack = ROOT / ".release-assets" / "folder-art.zip"
    if pack.exists():
        subprocess.run(["mmd", "-i", str(card), "::/SYSTEM/IMGS/CUSTOM",
                        "::/SYSTEM/IMGS2/CUSTOM"], check=False)
        with zipfile.ZipFile(pack) as bundle:
            for letter, folder in (("R", "ROMS"), ("S", "SYSTEM"), ("I", "IMGS")):
                for root_name in ("IMGS", "IMGS2"):
                    staged = work / f"{folder}-{root_name}.bmp"
                    staged.write_bytes(
                        bundle.read(f"SYSTEM/{root_name}/CUSTOM/{letter}.bmp"))
                    subprocess.run(
                        ["mcopy", "-o", "-i", str(card), str(staged),
                         f"::/SYSTEM/{root_name}/CUSTOM/{folder}.bmp"],
                        check=True)
    probe_src = work / "PROBE.NES"
    subprocess.run(["mcopy", "-i", str(card), "::/ROMS/PROBE.NES", str(probe_src)],
                   check=True)
    airtest_src = work / "AIRTEST.GBA"
    subprocess.run(["mcopy", "-i", str(card), "::/AIRTEST.GBA", str(airtest_src)],
                   check=True)
    for name in EXTRA_ROMS:
        src = airtest_src if name.endswith(".GBA") else probe_src
        subprocess.run(["mcopy", "-o", "-i", str(card), str(src), f"::/ROMS/{name}"],
                       check=True)
    settings = work / "SETTINGS.TXT"
    settings.write_bytes(
        f"Boot to = Start\r\nTheme = {args.theme}\r\nColour = Default\r\n"
        f"Thumbnails = Box\r\nView mode = List + art\r\n"
        f"Clock format = 24h\r\nHide system files = Off\r\n".encode())
    subprocess.run(["mcopy", "-o", "-i", str(card), str(settings),
                    "::/SYSTEM/SETTINGS.TXT"], check=True)
    favourite = work / "FAVOURITE.TXT"
    favourite.write_bytes(b"/ROMS/PROBE.NES\r\n/AIRTEST.GBA\r\n/ROMS/ZZLEGACY.GBA\r\n")
    subprocess.run(["mcopy", "-o", "-i", str(card), str(favourite),
                    "::/SYSTEM/FAVOURITE.TXT"], check=True)
    print(card, card.stat().st_size)


if __name__ == "__main__":
    main()
