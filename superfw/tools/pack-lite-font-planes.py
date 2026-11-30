#!/usr/bin/env python3
"""Reorder each CJK glyph into low-byte and high-byte planes before UPKR."""

import struct
import sys
from pathlib import Path

source, target = map(Path, sys.argv[1:])
pack = bytearray(source.read_bytes())
assert pack[:3] == b"FO\x01"
directory_end = 8 + 16 * pack[3]
font_end = struct.unpack_from("<I", pack, 4)[0]
assert directory_end <= font_end <= len(pack)

for first, last, flags, offset in struct.iter_unpack("<4I", pack[8:directory_end]):
    if first == 0x4E00:
        assert first <= last and flags == 1 and offset % 4 == 0
        start = directory_end + offset
        end = start + 32 * (last - first + 1)
        assert end <= font_end
        for position in range(start, end, 32):
            glyph = pack[position:position + 32]
            pack[position:position + 32] = glyph[::2] + glyph[1::2]
        break
else:
    raise SystemExit("CJK glyph block missing from Lite font pack")

target.write_bytes(pack)
