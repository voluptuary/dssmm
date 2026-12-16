#!/usr/bin/env python3
"""Verify the linked S8GBA payload, its type-13 loader case
and the .sms -> type 13 mapping in Check_file_type."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

source, kernel, build = map(Path, sys.argv[1:])
raw = (build / "s8gba.gba").read_bytes()
packed = (build / "s8gba.gba.lz").read_bytes()
nm = Path(os.environ["DEVKITARM"]) / "bin/arm-none-eabi-nm"
symbols = subprocess.check_output([nm, kernel.with_suffix(".elf")], text=True)
address = int(re.search(r"^([0-9a-f]+) \w s8gba_lz$", symbols, re.M)[1], 16)
offset = address - 0x08000000
assert offset >= 0 and offset % 4 == 0
assert kernel.read_bytes()[offset:offset + len(packed)] == packed
assert packed[0] == 0x10 and int.from_bytes(packed[1:4], "little") == len(raw)

text = source.read_text(errors="ignore")
fn_start = re.search(r"u32\s+Check_file_type\(TCHAR \*pfilename\)\s*\{", text).end()
fn_body = text[fn_start:text.index("\n}\n", fn_start)]
assert '"sms"' in fn_body
assert '"gg"' in fn_body
assert '"sg"' in fn_body
assert '"sc"' in fn_body
assert '"col"' in fn_body
assert "return 13;" in fn_body
assert "(is_EMU > 3) && (is_EMU < 17)" in text
assert "is_EMU == 13" in text  # type-13 loader case (bootmode 3 ROM entry)

start = re.search(r"u32\s+(?:IWRAM_CODE\s+)?LoadEMU2PSRAM\([^;{}]*\)\s*\{", text).end()
start = text.index("switch(is_EMU)", start)
cases = text[text.index("case 1:", start):text.index("default:", start)]
# Lane loader spellings (BIOS SWI 12h halfword variant on Original Omega).
for name in ("LZ77UnCompVram", "LZ77UnCompWram"):
    if name in cases:
        cases = cases.replace(name, "LZ77UnCompMock")
with tempfile.TemporaryDirectory(prefix="s8gba-payload-") as work:
    work = Path(work)
    subprocess.run(["gbalzss", "d", build / "s8gba.gba.lz", work / "unpacked"], check=True)
    assert (work / "unpacked").read_bytes() == raw
    (work / "test.c").write_text(r'''
#include <assert.h>
#include <stdint.h>
typedef uint32_t u32;
#define PSRAM_PLUGIN_WINDOW_BYTES 0x00400000u
static u32 satoru_lz[1];
static u32 pocketnes_lz[1];
static u32 image_lz[1];
static u32 gbavid_lz[1];
static u32 a26_lz[1];
static u32 pceadvance_lz[1];
static u32 s8gba_lz[1];
static u32 ngpgba_lz[1];
static u32 gbamp3_lz[1];
static u32 gbatxt_lz[1];
static u32 psram, calls;
#define PSRAMBase_S98 (&psram)
static int fits(u32 offset, u32 bytes) { return !offset && bytes <= PSRAM_PLUGIN_WINDOW_BYTES; }
#define PSRAM_LoadRangeFits fits
#define KernelPluginRangeFits fits
static void LZ77UnCompMock(const void *src, void *dst) {
    assert((src == satoru_lz || src == pocketnes_lz || src == image_lz || src == gbavid_lz || src == a26_lz || src == pceadvance_lz || src == s8gba_lz || src == ngpgba_lz || src == gbamp3_lz || src == gbatxt_lz) && dst == PSRAMBase_S98);
    ++calls;
}
static u32 load(u32 is_EMU) {
    u32 rom_start_address = 0;
    switch(is_EMU) {
''' + cases + r'''
    default: assert(0);
    }
    return rom_start_address;
load_failed:
    return 0;
}
int main(void) {
    for (u32 kind = 1; kind <= 13; ++kind) {
        if(kind > 2 && kind != 8 && kind != 9 && kind != 10 && kind != 11 && kind != 12 && kind != 13) continue;
        const u32 size = PAYLOAD_BYTES;
        u32 *lz = kind == 8 ? pocketnes_lz : kind == 9 ? image_lz : kind == 10 ? gbavid_lz : kind == 11 ? a26_lz : kind == 12 ? pceadvance_lz : kind == 13 ? s8gba_lz : satoru_lz;
        calls = 0;
        lz[0] = (size << 8) | 0x10;
        assert(load(kind) == size && calls == 1);
        lz[0] ^= 1;
        assert(!load(kind));
        lz[0] = (size << 8) | 0x110;
        assert(!load(kind));
        lz[0] = ((PSRAM_PLUGIN_WINDOW_BYTES + 4) << 8) | 0x10;
        assert(!load(kind));
        lz[0] = 0x10;
        assert(!load(kind) && calls == 1);
    }
}
''')
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                    f"-DPAYLOAD_BYTES={len(raw)}", work / "test.c", "-o", work / "test"], check=True)
    subprocess.run([work / "test"], check=True)
print(f"S8GBA: {len(raw)} exact linked bytes after LZ77 decode; "
      "type-13 loader bounds and extension mapping passed.")
