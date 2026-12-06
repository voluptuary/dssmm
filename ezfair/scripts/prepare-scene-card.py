#!/usr/bin/env python3
"""Prepare the customized SD card for the scenario-20 scene-walk capture.

Copies the `--box --favorites` fixture card built by build-air-mgba.py and:
- installs retail-style console showcase art from
  docs/media/demo-art/consoles/ (prebuilt DSSMM BMP pairs; Box art has
  transparent margins via the DST1/0x8000-sentinel method) into the
  mirrored TITLE/BOX artwork paths the SD browser and the synthetic NOR
  catalog look up,
- writes a Boot to Start settings file with an explicit View mode, and
- seeds three favourites (Recents come from the fixture RECENT.TXT).
"""
import argparse
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECT = Path(__file__).resolve().parents[1]
CONSOLES = ROOT / "docs" / "media" / "demo-art" / "consoles"
MIRROR_TITLE = "Z Mirrored Game " + "Artwork " * 14 + "Title"

# (console-art BMP relative to consoles/, fixture destination)
COPIES = [
    ("gba/golden_crest-title.bmp", "::/SYSTEM/IMGS/A/R/ARFX.bmp"),
    ("gba/golden_crest-box.bmp", "::/SYSTEM/IMGS2/A/R/ARFX.bmp"),
    ("gba/golden_crest-title.bmp", "::/SYSTEM/IMGS/AIRTEST.bmp"),
    ("gba/apex_circuit-title.bmp", "::/IMGS/Z/B/ZBFX.bmp"),
    ("gba/apex_circuit-title.bmp", "::/SYSTEM/IMGS/ROMS/ZZLEGACY.bmp"),
    ("gba/apex_circuit-title.bmp", "::/SYSTEM/IMGS/ZZLEGACY.bmp"),
    ("gba/apex_circuit-box.bmp", "::/SYSTEM/IMGS2/Z/B/ZBFX.bmp"),
    ("gba/apex_circuit-box.bmp", "::/SYSTEM/IMGS2/ROMS/ZZLEGACY.bmp"),
    ("nes/astro_knight-title.bmp", "::/SYSTEM/IMGS/ROMS/PROBE.bmp"),
    ("nes/astro_knight-box.bmp", "::/SYSTEM/IMGS2/ROMS/PROBE.bmp"),
    ("nes/dungeon_crest-title.bmp", "::/SYSTEM/IMGS/ROMS/AARDVARK.bmp"),
    ("nes/dungeon_crest-box.bmp", "::/SYSTEM/IMGS2/ROMS/AARDVARK.bmp"),
    ("gba/mech_tactics-title.bmp", f"::/SYSTEM/IMGS/ROMS/{MIRROR_TITLE}.bmp"),
    ("gba/mech_tactics-box.bmp", f"::/SYSTEM/IMGS2/ROMS/{MIRROR_TITLE}.bmp"),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", type=Path,
                        default=PROJECT / "build-mgba/fixture-sd.img",
                        help="fixture card from build-air-mgba.py --box --favorites")
    parser.add_argument("--out", type=Path, required=True, help="customized card image to write")
    parser.add_argument("--work", type=Path, default=None,
                        help="directory for staged BMPs (default: alongside --out)")
    args = parser.parse_args()
    work = args.work or (args.out.parent / (args.out.stem + "-art"))
    work.mkdir(parents=True, exist_ok=True)
    shutil.copy2(args.base, args.out)
    card = args.out
    for index, (rel, dest) in enumerate(COPIES):
        staged = work / f"art{index}.bmp"
        shutil.copy2(CONSOLES / rel, staged)
        subprocess.run(["mcopy", "-o", "-i", str(card), str(staged), dest],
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
