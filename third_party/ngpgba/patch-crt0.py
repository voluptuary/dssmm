#!/usr/bin/env python3
"""Skip devkitARM crt0's whole-EWRAM clear in the linked NGPGBA cartridge.

The stock crt0 clears all 256 KiB of EWRAM on ROM boot (DoEWRAMClear),
which wipes the DSSMM PogoShell argument block at 0x0203FBF8 before
main() can read it, so plugin-mode ROM loading never sees the kernel
ABI. Branch both boot-method checks straight to SkipEWRAMClear; the
normal .bss/.sbss range clears still run. Patch is verified against
the pinned offline crt0 byte patterns and fails loudly on mismatch.
"""
import struct
import sys

path = sys.argv[1]
data = bytearray(open(path, "rb").read())

# DoEWRAMClear body signature (movs r1,#64; lsls r1,r1,#12) at 0x126.
sig = bytes([0x40, 0x21, 0x09, 0x03])
off = 0x126
if data[off:off + 4] != sig:
    sys.exit(f"patch-crt0: DoEWRAMClear signature mismatch at {off:#x} "
             f"(got {data[off:off+4].hex()}); crt0 layout changed, refusing to patch")

# bcs.n DoEWRAMClear at 0x10c, bcc.n SkipEWRAMClear at 0x112.
for pc, expect in ((0x10C, 0xD20B), (0x112, 0xD30D)):
    got = struct.unpack_from("<H", data, pc)[0]
    if got != expect:
        sys.exit(f"patch-crt0: branch at {pc:#x} is {got:#06x}, expected {expect:#06x}; "
                 "crt0 layout changed, refusing to patch")

skip = 0x130  # SkipEWRAMClear
for pc in (0x10C, 0x112):
    imm = (skip - (pc + 4)) // 2
    struct.pack_into("<H", data, pc, 0xE000 | imm)

open(path, "wb").write(data)
print("patch-crt0: EWRAM whole-clear skipped (PogoShell ABI preserved)")
