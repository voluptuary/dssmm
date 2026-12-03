#!/usr/bin/env python3
"""Verify structural integrity of the AIR GBA payload without cartridge claims."""
import argparse
from pathlib import Path
import subprocess


HEADER_SIZE = 0xC0
# The standalone code must end before AIR's fixed-address asset segment.
ASSET_OFFSET = 0x08100000 - 0x08000000
EWRAM_START = 0x02000000
EWRAM_END = 0x02040000


def validate(payload):
    if len(payload) < HEADER_SIZE:
        raise ValueError(f"payload is shorter than the GBA header ({HEADER_SIZE} bytes)")
    if len(payload) % 4:
        raise ValueError("payload size is not word-aligned")
    if len(payload) > ASSET_OFFSET:
        raise ValueError("payload overlaps the AIR ROM asset segment")

    entry = int.from_bytes(payload[:4], "little")
    if entry >> 24 != 0xEA:
        raise ValueError("GBA entry point is not an ARM branch instruction")
    displacement = entry & 0xFFFFFF
    if displacement & 0x800000:
        displacement -= 1 << 24
    entry_offset = 8 + (displacement << 2)
    if not HEADER_SIZE <= entry_offset < len(payload):
        raise ValueError(f"GBA entry point targets outside the payload: {entry_offset:#x}")

    title = payload[0xA0:0xAC].split(b"\0", 1)[0].rstrip(b" ")
    if not title or any(byte < 0x20 or byte > 0x7E for byte in title):
        raise ValueError("GBA title is empty or contains non-printable bytes")
    if payload[0xB2] != 0x96:
        raise ValueError("GBA fixed header byte is not 0x96")

    checksum = (-sum(payload[0xA0:0xBD]) - 0x19) & 0xFF
    if payload[0xBD] != checksum:
        raise ValueError(
            f"GBA header checksum is {payload[0xBD]:#04x}, expected {checksum:#04x}"
        )
    return {
        "size_bytes": len(payload),
        "title": title.decode("ascii"),
        "entry_offset": entry_offset,
    }


def validate_ewram(symbols):
    for line in symbols.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[0] == "__eheap_start":
            static_end = int(fields[2], 16)
            if not EWRAM_START <= static_end <= EWRAM_END:
                raise ValueError(f"static data ends outside EWRAM at {static_end:#010x}")
            return EWRAM_END - static_end
    raise ValueError("ELF is missing the __eheap_start linker symbol")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("payload", type=Path)
    parser.add_argument("--elf", type=Path, help="also check the linked EWRAM limit")
    args = parser.parse_args(argv)
    try:
        details = validate(args.payload.read_bytes())
        if args.elf:
            symbols = subprocess.check_output(
                ["arm-none-eabi-nm", "--defined-only", "--format=posix", args.elf],
                text=True,
            )
            print(f"AIR static EWRAM layout PASS: {validate_ewram(symbols)} bytes free")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"invalid AIR GBA payload: {error}\n")
    print(
        "AIR GBA payload structure PASS: "
        f"{details['title']}, {details['size_bytes']} bytes, "
        f"entry {details['entry_offset']:#x}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
