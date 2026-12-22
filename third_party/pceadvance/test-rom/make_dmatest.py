#!/usr/bin/env python3
"""Build the PCEAdvance VDC DMA differential test ROM (GPL-2.0-or-later).

Assembles dmatest.asm with pceas, pads the bank-0 image to 64 KiB
with $FF, and writes test-roms/pce-dmatest.pce.

pceas is taken from $PCEAS if set, else the vendored offline copy at
vendor/offline/tools/pceas. Rebuilding the ROM itself is optional:
the built ROM is committed in test-roms/ for offline harness use.
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))


def find_pceas():
    env = os.environ.get("PCEAS")
    candidates = [
        env,
        os.path.join(ROOT, "vendor", "offline", "tools", "pceas"),
        os.path.join(ROOT, "work", "huc", "src", "mkit", "as", "pceas"),
    ]
    for c in candidates:
        if c and os.path.isfile(c) and os.access(c, os.X_OK):
            return c
    raise SystemExit("pceas not found: set $PCEAS or vendor it under vendor/offline/tools/")


def main():
    build_dir = os.path.join(HERE, "build")
    os.makedirs(build_dir, exist_ok=True)
    asm = os.path.join(HERE, "dmatest.asm")
    raw = os.path.join(build_dir, "dmatest.raw")
    pceas = find_pceas()
    r = subprocess.run([pceas, "--raw", "-l", "0", "-o", raw, asm],
                       cwd=build_dir, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout)
        print(r.stderr, file=sys.stderr)
        raise SystemExit("pceas failed")
    with open(raw, "rb") as f:
        bank0 = f.read()
    if len(bank0) > 0x2000:
        raise SystemExit(f"bank0 image too big: {len(bank0)} bytes")
    rom = bytearray(b"\xff" * 0x10000)
    rom[0:len(bank0)] = bank0
    reset_vec = struct.unpack_from("<H", rom, 0x1FFE)[0]
    if reset_vec != 0xE010 or rom[0x10] != 0x78:
        raise SystemExit(f"bad layout: reset vec {reset_vec:#x} first op {rom[0x10]:#x}")
    out_path = os.path.join(ROOT, "test-roms", "pce-dmatest.pce")
    with open(out_path, "wb") as f:
        f.write(rom)
    import hashlib
    print(f"{out_path} ({len(rom)} B) sha256 {hashlib.sha256(rom).hexdigest()}")


if __name__ == "__main__":
    main()
