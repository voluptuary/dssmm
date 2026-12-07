#!/usr/bin/env python3
"""Blank the CJK Unified Ideographs block (U+4E00..) in a font pack.

The SD (512 KiB) and Lite (496 KiB) images cannot carry the full glyph
set alongside the bundled emulators, so their packs drop Chinese (and
other CJK-ideograph) glyph coverage: the directory entry is kept and
every glyph is zeroed, rendering as blank width-16 cells. All other
blocks (Latin/Greek/Cyrillic, kana, Ext-B punctuation, Hangul jamo
decomposition data) and the appended background/icon asset keep their
exact bytes and offsets, so shipped Chis packs are unaffected.
"""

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
        assert flags == 1 and offset % 4 == 0, "unexpected CJK block layout"
        start = directory_end + offset
        end = start + 32 * (last - first + 1)
        assert end <= font_end
        pack[start:end] = b"\x00" * (end - start)
        break
else:
    raise SystemExit("CJK glyph block missing from font pack")

target.write_bytes(pack)
