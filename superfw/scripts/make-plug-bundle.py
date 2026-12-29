#!/usr/bin/env python3
"""Build the /SYSTEM/PLUG bundle for a SuperFW board image.

A board image only carries the players that fit its flash budget. The
loader still probes /SYSTEM/PLUG/<extension>.<bin|gba|mb|mbz> first
(pogo_plugin_candidate_path), so a single drop-in ZIP can restore the
missing players on that board.

The missing set is derived from the board image's own bundled asset
directory, never from a hand-kept list, so the bundle changes with the
release's board configuration. Sources are the same pinned plugin builds
the firmware embeds (superfw/build/*.gba), which are vendored from
voluptuary/pogo.gba.

Usage:
  make-plug-bundle.py --image superfw.gba --elf firmware.elf \
      --plugins build --out superfw-plug-bundle-sd-lite.zip [--board-label sd-lite]

SD and Lite always bundle the same player set, so one run on either image
produces the single shared bundle; do not attach one per board.
"""
from pathlib import Path
import argparse
import hashlib
import struct
import subprocess
import sys
import zipfile

# Extension aliases served by one plugin payload. The loader probes the
# ROM's own extension, so every alias needs its own /SYSTEM/PLUG file.
SERVICES = (
    # (extensions, asset tag, source binary, display name)
    (("pce",), "PCEA", "pceadvance.gba", "PCEAdvance"),
    (("a26",), "A260", "a26.gba", "2600 GBA"),
    (("ngp", "ngc"), "NGPG", "ngpgba.gba", "NGPGBA"),
    (("txt", "md"), "GBTX", "txt.gba", "GBAtxt"),
    (("jpg", "jpeg", "png", "gif", "bmp"), "IMGV", "image.gba", "Image Viewer"),
)


def symbols(elf: Path) -> dict[str, int]:
    out = subprocess.check_output(["arm-none-eabi-nm", str(elf)], text=True)
    return {row.split()[-1]: int(row.split()[0], 16)
            for row in out.splitlines() if len(row.split()) == 3}


def bundled_assets(image: Path, elf: Path) -> tuple[str, dict[str, int]]:
    data = image.read_bytes()
    syms = symbols(elf)
    base = syms["_start"]
    extended = b"Chis" in data[0xd0:0xe0]
    board = "chis" if extended else "lite" if b"Lite" in data[0xd0:0xe0] else "sd"
    assets: dict[str, int] = {}
    offset, limit = syms["assets_start"] - base, syms["assets_end"] - base
    directory = data[offset:limit]
    if "satoru_prefix" in syms:
        directory = data[syms["satoru_prefix"] - base:syms["satoru_prefix_end"] - base] + directory
    elif "gbamp3_emu_start" in syms:
        prefix = data[syms["gbamp3_emu_start"] - base - 8:syms["gbamp3_emu_end"] - base]
        directory = prefix.ljust((len(prefix) + 3) & ~3, b"\0") + directory
    cursor, end = 0, len(directory)
    while cursor + 8 <= end:
        raw_tag = directory[cursor:cursor + 4]
        size = struct.unpack_from("<I", directory, cursor + 4)[0]
        cursor += 8
        if not size:
            break
        tag = raw_tag.decode("ascii")
        if tag in assets or cursor + size > end:
            raise SystemExit("Invalid bundled asset directory")
        assets[tag] = size
        cursor += (size + 3) & ~3
    return board, assets


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--elf", type=Path, required=True)
    parser.add_argument("--plugins", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--board-label")
    args = parser.parse_args()

    board, assets = bundled_assets(args.image, args.elf)
    label = args.board_label or board
    entries: dict[str, Path] = {}
    names: list[str] = []
    for extensions, tag, binary, display in SERVICES:
        if tag in assets:
            continue
        source = args.plugins / binary
        if not source.is_file():
            raise SystemExit(f"Missing plugin build: {source}")
        names.append(display)
        for extension in extensions:
            entries[f"SYSTEM/PLUG/{extension}.gba"] = source

    if not entries:
        print(f"{label}: no missing players; no bundle written")
        return 0

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in sorted(entries):
            source = entries[name]
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o644 << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, source.read_bytes())
    print(f"{label}: {', '.join(names)}")
    for name in sorted(entries):
        print(f"  {name} <- {entries[name].name} {sha256(entries[name])}")
    print(f"bundle: {args.out} sha256={sha256(args.out)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
