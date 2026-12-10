#!/usr/bin/env python3
"""Generate minimal synthetic test ROMs for harness load tests.

Each ROM is original DSSMM-generated content (this script):
header-correct minimal programs that sit in an idle loop after
basic init. They exist so every built-in plugin can be proven to
load and hand off in the lane test harnesses on every system,
without commercial ROMs. Real open-source ROMs with verified
permissive licenses are copied separately by the committer
(see test-roms/README.md).
"""
import struct
from pathlib import Path

OUT = Path("test-roms")
OUT.mkdir(exist_ok=True)

# --- Game Boy / Game Boy Color (32 KiB DMG layout) ---
GB_LOGO = bytes.fromhex(
    'CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDD999'
    'BBBB67636E0EECCCDDDC9999BB9B33 3E'.replace(' ', ''))

def make_gb(path, cgb=False, title=b'DSSMM TEST'):
    rom = bytearray(32768)
    rom[0x100:0x104] = bytes.fromhex('c3500100')          # JP $0150
    rom[0x104:0x134] = GB_LOGO.ljust(48, b"\0")[:48]
    rom[0x134:0x143] = title.ljust(15, b' ')[:15]
    if cgb:
        rom[0x143] = 0x80                                  # CGB flag
    # code at 0x150: di; ld a,$91; ld ($FF40),a; ld a,$E4; ld ($FF47),a; jr -3
    code = bytes.fromhex('f33100d0afe04021008006083eaa223ecc220520f7afe042e0433ee4e047')
    code += bytes.fromhex('3e91e04018fe')
    rom[0x150:0x150 + len(code)] = code
    checksum = 0
    for v in rom[0x134:0x14d]:
        checksum = (checksum - v - 1) & 255
    rom[0x14d] = checksum
    struct.pack_into('>H', rom, 0x14e, (sum(rom[:0x14e]) + sum(rom[0x150:])) & 65535)
    path.write_bytes(bytes(rom))

# --- NES (iNES, 16 KiB PRG + 8 KiB CHR, NROM) ---
def make_nes(path):
    prg = bytearray(16384)
    chr_data = bytearray(8192)
    chr_data[16:24] = b'\xff' * 8                          # tile 1 solid
    code = bytearray()
    code += bytes.fromhex('78d8a2ff9a')                    # SEI CLD LDX#$FF TXS
    for _ in range(2):
        code += bytes.fromhex('2c022010fb')                # BIT $2002 BPL -5
    code += bytes.fromhex('a93f8d0620a9008d0620a9308d0720')  # palette
    code += bytes.fromhex('a9208d0620a9008d0620')          # PPUADDR $2000
    for _ in range(4):
        code += bytes.fromhex('a200a9018d0720e8d0f8')      # fill tile1 x256
    code += bytes.fromhex('a9008d0020a91e8d0120')          # PPUCTRL=0 PPUMASK bg on
    jmp = 0x8000 + len(code)
    code += bytes([0x4C, jmp & 0xFF, jmp >> 8])            # JMP self
    prg[0:len(code)] = code
    prg[0x3FFA:0x4000] = bytes([0, 0, 0, 0x80, 0, 0])      # vectors: RESET $8000
    header = b'NES\x1a' + bytes([1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    path.write_bytes(header + bytes(prg) + bytes(chr_data))

# --- SEGA 8-bit (SMS/GG share the 32 KiB TMR SEGA header) ---
def make_sega(path, region_byte):
    rom = bytearray(32768)
    rom[0x0000:0x0003] = bytes([0xC3, 0x1B, 0x00])         # JP $001B (init stub)
    for i in range(0x03, 0x10):
        rom[i] = 0x00
    rom[0x001B:0x001E] = bytes([0xC3, 0x1B, 0x00])         # loop: JP $001B
    rom[0x7FF0:0x7FF8] = b'TMR SEGA'
    rom[0x7FFC] = region_byte
    rom[0x7FFD] = 0x00
    rom[0x7FFE] = 0x00
    rom[0x7FFF] = 0x00
    # checksum: low 16 bits of sum of all bytes except the checksum field
    total = sum(rom) & 0xFFFF
    struct.pack_into('<H', rom, 0x7FF8, (-total) & 0xFFFF)
    path.write_bytes(bytes(rom))

# --- SG-1000 / SC-3000 (headerless, entry at $0000) ---
def make_sg(path):
    rom = bytearray(8192)
    rom[0x0000:0x0003] = bytes([0xC3, 0x03, 0x00])         # JP $0003
    rom[0x0003:0x0006] = bytes([0xC3, 0x03, 0x00])         # loop
    path.write_bytes(bytes(rom))

# --- ColecoVision (cart mapped at $8000; 3 NOPs then JP) ---
def make_coleco(path):
    rom = bytearray(8192)
    rom[0x0000:0x0003] = bytes([0x00, 0x00, 0x00])         # NOP NOP NOP
    rom[0x0003:0x0006] = bytes([0xC3, 0x06, 0x80])         # JP $8006
    rom[0x0006:0x0009] = bytes([0xC3, 0x06, 0x80])         # loop at $8006
    path.write_bytes(bytes(rom))

# --- Atari 2600 (4 KiB cart at $F000) ---
def make_a26(path):
    rom = bytearray(4096)
    rom[0x0000:0x0001] = bytes([0x78])                     # SEI
    rom[0x0001:0x0002] = bytes([0xD8])                     # CLD
    rom[0x0002:0x0005] = bytes([0x4C, 0x02, 0xF0])         # JMP $F002 (loop)
    struct.pack_into('<H', rom, 0xFFC, 0xF000)             # RESET vector
    path.write_bytes(bytes(rom))

make_gb(OUT / "dssmm-test.gb")
make_gb(OUT / "dssmm-test.gbc", cgb=True)
make_nes(OUT / "dssmm-test.nes")
make_sega(OUT / "dssmm-test.sms", 0x40)
make_sega(OUT / "dssmm-test.gg", 0x40)
make_sg(OUT / "dssmm-test.sg")
make_sg(OUT / "dssmm-test.sc")
make_coleco(OUT / "dssmm-test.col")
make_a26(OUT / "dssmm-test.a26")
print("generated synthetic ROMs in", OUT)
