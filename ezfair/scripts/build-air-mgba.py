#!/usr/bin/env python3
"""Build the AIR kernel with an mGBA-only, read-only SD sector bridge."""
import argparse
from pathlib import Path
import struct
import subprocess

from air_theme import apply_theme
from package_air import ASSET_OFFSET, ASSET_SIZE, assemble
from verify_air_payload import validate


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-mgba"
CARD_OFFSET = 0x400000
ROM_LIMIT = 0x2000000
SECTOR = 512
WRAPS = (
    "disk_initialize disk_status disk_read disk_write SD_Disable Set_RTC_status "
    "Check_FW_update rtc_enable rtc_disenable rtc_gettime Read_SET_info Read_sav_info "
    "f_mount f_chdir Check_cheat_file scanKeys"
).split()


def build_kernel():
    dirs = ("source", "source/ff16")
    sources = sorted(p.name for directory in dirs for p in (ROOT / directory).glob("*.c"))
    output = BUILD / "air-mgba-payload"
    subprocess.run([
        "make", "BUILD=build-mgba", "TARGET=air-mgba-payload", f"OUTPUT={output}",
        "SOURCES=source source/ff16 tests",
        "CFILES=" + " ".join(sources + ["air-sd-mgba.c"]),
        "LDFLAGS=-g -mthumb -mthumb-interwork -Wl,-Map,air-mgba.map "
        + " ".join("-Wl,--wrap=" + symbol for symbol in WRAPS),
    ], cwd=ROOT, check=True)
    return output.with_suffix(".gba").read_bytes()


def make_fixture_card(payload, card):
    # Copy the standard GBA header and give our synthetic ROM a distinct game
    # code. Its only instruction is a branch to itself.
    game = bytearray(payload[:0xc0])
    game[0xac:0xb0] = b"ARFX"
    game[0xbd] = (-sum(game[0xa0:0xbd]) - 0x19) & 0xff
    game += struct.pack("<I", 0xeafffffe)
    rom = BUILD / "AIRTEST.GBA"
    rom.write_bytes(game)
    plugin = BUILD / "nes.bin"
    plugin.write_bytes(b"AIR POGO" + bytes(249))
    nes = BUILD / "PROBE.NES"
    nes.write_bytes(b"NES\x1a\x01" + bytes(11 + 16384))
    recent = BUILD / "RECENT.TXT"
    recent.write_text("/ROMS/PROBE.NES\n/AIRTEST.GBA\n", encoding="ascii")
    with card.open("wb") as file:
        file.truncate(64 * 1024 * 1024)
    subprocess.run(["mkfs.fat", "-F", "32", str(card)], check=True)
    subprocess.run(["mmd", "-i", str(card), "::/SYSTEM", "::/SYSTEM/PLUG", "::/ROMS"], check=True)
    for local, dest in ((rom, "::/"), (plugin, "::/SYSTEM/PLUG/"), (nes, "::/ROMS/"),
                        (nes, "::/ROMS/AARDVARK.NES"), (recent, "::/SYSTEM/")):
        subprocess.run(["mcopy", "-i", str(card), str(local), dest], check=True)


def embed_card(rom, card, automated):
    size = card.stat().st_size
    if not size or size % SECTOR or size // SECTOR > 0xffffffff:
        raise ValueError("SD image must contain whole 512-byte sectors")
    if len(rom) > CARD_OFFSET - 16:
        raise ValueError("AIR emulator ROM overlaps the SD image metadata")
    # The GBA ROM window is 32 MiB. Reconstruct the unused zero-filled tail
    # in the sector bridge so ordinary larger FAT images can still be used.
    limit = ROM_LIMIT - CARD_OFFSET
    with card.open("rb") as stream:
        data = stream.read(limit)
        while chunk := stream.read(1024 * 1024):
            if chunk.strip(b"\0"):
                raise ValueError("nonzero SD image data exceeds the mGBA fixture's ROM window")
    sectors = (len(data.rstrip(b"\0")) + SECTOR - 1) // SECTOR
    metadata = struct.pack("<4sIII", b"SAIR", size // SECTOR, sectors, automated)
    return rom.ljust(CARD_OFFSET - len(metadata), b"\0") + metadata + data[:sectors * SECTOR]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd-image", type=Path, help="use an existing image instead of building the fixture")
    parser.add_argument("--assets", type=Path, help="use a verified stock or custom image.bin instead of synthetic assets")
    args = parser.parse_args()
    payload = build_kernel()
    validate(payload)
    if args.assets:
        rom = assemble(payload, args.assets.read_bytes())
    else:
        assets = bytearray(ASSET_SIZE)
        struct.pack_into("<H", assets, 0x94410, 0x7fff)  # text
        rom = payload.ljust(ASSET_OFFSET, b"\0") + apply_theme(assets)
    card = args.sd_image
    if card is None:
        card = BUILD / "fixture-sd.img"
        make_fixture_card(payload, card)
    output = BUILD / "air-sd-fixture.gba"
    output.write_bytes(embed_card(rom, card, args.sd_image is None))
    print(output)


if __name__ == "__main__":
    main()
