#!/usr/bin/env python3
"""Build the PCEAdvance sprite-test HuCARD ROM (smoke variant with one static sprite) (GPL-2.0-or-later).

Generates font.bin (8x8 planar tiles for ASCII 32..95) and tilemap.bin
(64x32 words), assembles sprite.asm with pceas, pads the bank-0 image
to 128 KiB with $FF, and writes test-roms/pce-sprite.pce.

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

FONT = {
    "A": [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#", "....."],
    "B": ["####.", "#...#", "#...#", "####.", "#...#", "#...#", "####.", "....."],
    "C": [".####", "#....", "#....", "#....", "#....", "#....", ".####", "....."],
    "D": ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####.", "....."],
    "E": ["######", "#.....", "#.....", "####..", "#.....", "#.....", "######", "....."],
    "F": ["######", "#.....", "#.....", "####..", "#.....", "#.....", "#.....", "....."],
    "G": [".####", "#....", "#....", "#.###", "#...#", "#...#", ".####", "....."],
    "H": ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#", "....."],
    "I": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####", "....."],
    "J": ["..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##..", "....."],
    "K": ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#", "....."],
    "L": ["#.....", "#.....", "#.....", "#.....", "#.....", "#.....", "######", "....."],
    "M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#", "....."],
    "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#", "....."],
    "O": [".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###.", "....."],
    "P": ["####.", "#...#", "#...#", "####.", "#.....", "#.....", "#.....", "....."],
    "Q": [".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#", "....."],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#", "....."],
    "S": [".####", "#....", "#....", ".###.", ".....#", ".....#", "####.", "....."],
    "T": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#..", "....."],
    "U": ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###.", "....."],
    "V": ["#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#..", "....."],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#", "....."],
    "X": ["#...#", ".#.#.", "..#..", "..#..", "..#..", ".#.#.", "#...#", "....."],
    "Y": ["#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#..", "....."],
    "Z": ["######", "....#.", "...#..", "..#...", ".#....", "#.....", "######", "....."],
    "0": [".###.", "#..##", "#.#.#", "##..#", "#...#", "#...#", ".###.", "....."],
    "1": ["..#..", ".##..", "..#..", "..#..", "..#..", "..#..", "#####", "....."],
    "2": [".###.", "#...#", "....#", "..##.", ".#...", "#....", "#####", "....."],
    "3": [".###.", "#...#", "....#", "..##.", "....#", "#...#", ".###.", "....."],
    "4": ["...#.", "..##.", ".#.#.", "#####", "...#.", "...#.", "...#.", "....."],
    "5": ["#####", "#....", "####.", "....#", "....#", "#...#", ".###.", "....."],
    "6": [".###.", "#....", "#....", "####.", "#...#", "#...#", ".###.", "....."],
    "7": ["#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#..", "....."],
    "8": [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###.", "....."],
    "9": [".###.", "#...#", "#...#", ".####", "....#", "....#", ".###.", "....."],
    " ": ["....."] * 8,
    ":": [".....", "..#..", "..#..", ".....", "..#..", "..#..", ".....", "....."],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", ".....", "....."],
    ".": [".....", ".....", ".....", ".....", ".....", "..#..", "..#..", "....."],
    "/": ["....#", "...#.", "...#.", "..#..", ".#...", "#....", "#....", "....."],
    "!": ["..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#..", "....."],
    "?": [".###.", "#...#", "....#", "..##.", "..#..", ".....", "..#..", "....."],
}

LINES = [
    (2, "PCEADVANCE SMOKE TEST"),
    (4, "VDC OK  VCE OK  CPU OK"),
    (6, "PRESS DPAD TO SCROLL"),
    (8, "BUTTON I CHANGES BG"),
    (10, "HU6280 READY"),
]


def build_font():
    out = bytearray()
    for code in range(32, 96):
        rows = FONT.get(chr(code)) or FONT[" "]
        plane0 = []
        for r in range(8):
            byte = 0
            for c, ch in enumerate(rows[r].ljust(8, ".")[:8]):
                if ch == "#":
                    byte |= 1 << (7 - c)
            plane0.append(byte)
        # PCE VDC tile format in VRAM: 16 words: word r (0..7) =
        # plane0 row r (low byte) | plane1 row r (high byte); words
        # 8..15 likewise for planes 2/3. Planes 1-3 are zero here
        # (single-colour glyphs, colour index 1).
        for b in plane0:
            out += bytes([b, 0])
        out += bytes(16)
    return bytes(out)


def build_tilemap():
    words = [256] * (64 * 32)  # tile 256 = space glyph
    for row, text in LINES:
        for i, ch in enumerate(text.upper()):
            if 32 <= ord(ch) <= 95:
                words[row * 64 + 1 + i] = 256 + (ord(ch) - 32)
    return b"".join(struct.pack("<H", w) for w in words)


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
    with open(os.path.join(build_dir, "font.bin"), "wb") as f:
        f.write(build_font())
    with open(os.path.join(build_dir, "tilemap.bin"), "wb") as f:
        f.write(build_tilemap())
    asm = os.path.join(HERE, "sprite.asm")
    raw = os.path.join(build_dir, "sprite.raw")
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
    rom = bytearray(b"\xff" * 0x20000)
    rom[0:len(bank0)] = bank0
    reset_vec = struct.unpack_from("<H", rom, 0x1FFE)[0]
    if reset_vec != 0xE010 or rom[0x10] != 0x78:
        raise SystemExit(f"bad layout: reset vec {reset_vec:#x} first op {rom[0x10]:#x}")
    out_path = os.path.join(ROOT, "test-roms", "pce-sprite.pce")
    with open(out_path, "wb") as f:
        f.write(rom)
    import hashlib
    print(f"{out_path} ({len(rom)} B) sha256 {hashlib.sha256(rom).hexdigest()}")


if __name__ == "__main__":
    main()
