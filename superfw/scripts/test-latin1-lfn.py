#!/usr/bin/env python3
"""Latin-1 filename round-trip through the lane's FatFs build.

SuperFW FatFs runs in UTF-8 LFN mode (FF_LFN_UNICODE=2), so this copy
asserts UTF-8 byte names instead of the EZ lanes' CP936 private pairs.

Builds a small FAT16 image with UTF-16 LFN entries whose names contain
characters GBK cannot map (Niño, Zoë, Über) plus control cases (é, which
GBK maps, a CJK name, and a plain 8.3 name), compiles the lane's
ff.c/ffunicode.c/ffsystem.c on the host with a file-backed diskio, then
asserts that (a) f_readdir reports the expected UTF-8 byte names and
(b) f_open by that reported name succeeds and returns the planted
content (the EZ-lane copies of this test assert CP936 private-pair
names instead).

Run from the lane root (the verifier does this). The FatFs source
directory is auto-detected (ff15 or ff16) under this project directory,
so the same script serves every EZ lane.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FFDIRS = sorted(ROOT.rglob('ffunicode.c'))
FFDIR = next(p.parent for p in FFDIRS if p.parent.name in ('ff15', 'ff16', 'fatfs'))
assert (FFDIR / 'ff.c').exists() and (FFDIR / 'ffsystem.c').exists(), FFDIR

BPS = 512
SPC = 1
RSVD = 1
NFATS = 2
ROOT_ENTRIES = 16
ROOT_SECS = ROOT_ENTRIES * 32 // BPS
TOTSECS = 2048
FATSECS = 8

# (display name (str), SFN 11 bytes, content bytes, expected fname bytes)
PLAIN = 'PLAIN.GBA'
FILES = [
    ('Niño Zoë.gba', b'NIOZO~1 GBA', b'NINO-CONTENT-0123456789',
     'Niño Zoë.gba'.encode('utf-8')),
    ('Café Über.txt', b'CAFEUB~1TXT', b'CAFE-CONTENT-0123456789',
     'Café Über.txt'.encode('utf-8')),
    ('中文.gba', b'ZHONGW~1GBA', b'CJK-CONTENT-0123456789',
     '中文.gba'.encode('utf-8')),
    (PLAIN, b'PLAIN   GBA', b'PLAIN-CONTENT-0123456789', PLAIN.encode()),
]


def lfn_checksum(sfn11: bytes) -> int:
    s = 0
    for b in sfn11:
        s = (((s & 1) << 7) | (s >> 1)) + b
        s &= 0xFF
    return s


def build_image(path: Path) -> None:
    img = bytearray(TOTSECS * BPS)
    # Boot sector / BPB (FAT16)
    img[0:3] = b'\xeb\x3c\x90'
    img[3:11] = b'MSDOS5.0'
    img[11:13] = BPS.to_bytes(2, 'little')
    img[13] = SPC
    img[14:16] = RSVD.to_bytes(2, 'little')
    img[16] = NFATS
    img[17:19] = ROOT_ENTRIES.to_bytes(2, 'little')
    img[19:21] = TOTSECS.to_bytes(2, 'little')
    img[21] = 0xF8
    img[22:24] = FATSECS.to_bytes(2, 'little')
    img[24:26] = (32).to_bytes(2, 'little')
    img[26:28] = (64).to_bytes(2, 'little')
    img[28:32] = (0).to_bytes(4, 'little')
    img[32:36] = (0).to_bytes(4, 'little')
    img[36] = 0x80
    img[38] = 0x29
    img[39:43] = (0x1234ABCD).to_bytes(4, 'little')
    img[43:54] = b'NO NAME    '
    img[54:62] = b'FAT16   '
    img[510:512] = b'\x55\xaa'
    fat_off = RSVD * BPS
    root_off = (RSVD + NFATS * FATSECS) * BPS
    data_off = root_off + ROOT_SECS * BPS
    # FAT[0..1] reserved, clusters 2..5 EOF chain single each
    for i in range(len(FILES)):
        cl = 2 + i
        img[fat_off + 2 * i: fat_off + 2 * i + 2] = (0xFFF8 if i == 0 else 0xFFFF).to_bytes(2, 'little') if i == 0 else b''
    img[fat_off:fat_off + 2] = (0xFFF8).to_bytes(2, 'little')
    img[fat_off + 2:fat_off + 4] = (0xFFFF).to_bytes(2, 'little')
    for i in range(len(FILES)):
        cl = 2 + i
        img[fat_off + cl * 2: fat_off + cl * 2 + 2] = (0xFFFF).to_bytes(2, 'little')
        off = data_off + (cl - 2) * SPC * BPS
        img[off:off + len(FILES[i][2])] = FILES[i][2]
    # Root directory entries
    pos = root_off
    for idx, (name, sfn, content, _expected) in enumerate(FILES):
        cl = 2 + idx
        if name != PLAIN:
            u16 = name.encode('utf-16-le') + b'\x00\x00'
            units = [int.from_bytes(u16[i:i + 2], 'little') for i in range(0, len(u16), 2)]
            nent = (len(units) + 12) // 13
            chk = lfn_checksum(sfn)
            for phys in range(nent):
                e = nent - 1 - phys
                seq = (nent - phys) | (0x40 if phys == 0 else 0)
                ent = bytearray(32)
                ent[0] = seq
                ent[11] = 0x0F
                ent[13] = chk
                part = units[e * 13:(e + 1) * 13]
                offs = [1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30]
                for si, o in enumerate(offs):
                    if si < len(part):
                        ent[o] = part[si] & 0xFF
                        ent[o + 1] = (part[si] >> 8) & 0xFF
                    else:
                        ent[o] = 0xFF
                        ent[o + 1] = 0xFF
                img[pos:pos + 32] = ent
                pos += 32
        ent = bytearray(32)
        ent[0:11] = sfn
        ent[11] = 0x20
        ent[26:28] = cl.to_bytes(2, 'little')
        ent[28:32] = len(content).to_bytes(4, 'little')
        img[pos:pos + 32] = ent
        pos += 32
    path.write_bytes(bytes(img))


HARNESS = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"

static FILE *img;
DSTATUS disk_initialize(BYTE pdrv) { (void)pdrv; return 0; }
DSTATUS disk_status(BYTE pdrv) { (void)pdrv; return 0; }
DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    (void)pdrv;
    if (fseek(img, (long)sector * 512L, SEEK_SET)) return RES_ERROR;
    return fread(buff, 512, count, img) == count ? RES_OK : RES_ERROR;
}
DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    (void)pdrv;
    if (fseek(img, (long)sector * 512L, SEEK_SET)) return RES_ERROR;
    return fwrite(buff, 512, count, img) == count ? RES_OK : RES_ERROR;
}
DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    (void)pdrv; (void)cmd; (void)buff; return RES_OK;
}

DWORD get_fattime(void) { return 0; }
static void hexprint(const unsigned char *p, unsigned n) {
    for (unsigned i = 0; i < n; i++) printf("%02X", p[i]);
}
int main(int argc, char **argv) {
    static FATFS fs;
    img = fopen(argv[1], "rb+");
    if (!img) return 2;
    if (f_mount(&fs, "", 0) != FR_OK) { printf("MOUNT FAIL\n"); return 3; }
    DIR dir;
    if (f_opendir(&dir, "/") != FR_OK) { printf("OPENDIR FAIL\n"); return 4; }
    FILINFO info;
    while (f_readdir(&dir, &info) == FR_OK && info.fname[0]) {
        printf("NAME ");
        hexprint((const unsigned char *)info.fname, strlen(info.fname));
        printf("\n");
        FIL fil;
        if (f_open(&fil, info.fname, FA_READ) == FR_OK) {
            unsigned char buf[64];
            UINT got = 0;
            f_read(&fil, buf, sizeof(buf) - 1, &got);
            printf("OPENOK ");
            hexprint((const unsigned char *)info.fname, strlen(info.fname));
            printf(" ");
            hexprint(buf, got);
            printf("\n");
            f_close(&fil);
        } else {
            printf("OPENFAIL ");
            hexprint((const unsigned char *)info.fname, strlen(info.fname));
            printf("\n");
        }
    }
    f_closedir(&dir);
    return 0;
}
'''


def main() -> int:
    with tempfile.TemporaryDirectory(prefix='latin1-lfn-') as td:
        td = Path(td)
        image = td / 'card.img'
        build_image(image)
        harness = td / 'harness.c'
        harness.write_text(HARNESS)
        exe = td / 'harness'
        subprocess.run(
            ['gcc', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter',
             '-I', str(FFDIR), str(harness), str(FFDIR / 'ff.c'),
             str(FFDIR / 'ffunicode.c'), str(FFDIR / 'ffsystem.c'),
             '-o', str(exe)],
            check=True)
        out = subprocess.run([str(exe), str(image)], check=True,
                             capture_output=True, text=True).stdout
        names = {}
        opens = {}
        for line in out.splitlines():
            parts = line.split()
            if not parts:
                continue
            if parts[0] == 'NAME':
                names[bytes.fromhex(parts[1])] = True
            elif parts[0] == 'OPENOK':
                opens[bytes.fromhex(parts[1])] = bytes.fromhex(parts[2])
            elif parts[0] == 'OPENFAIL':
                opens[bytes.fromhex(parts[1])] = None
        failures = []
        for _name, _sfn, content, expected in FILES:
            if expected not in names:
                failures.append(f'missing expected fname bytes {expected.hex()} (got '
                                + ', '.join(n.hex() for n in names) + ')')
            got = opens.get(expected)
            if got != content:
                failures.append(f'open/read mismatch for {expected.hex()}: got {got!r}')
        if failures:
            print('FAIL')
            for f in failures:
                print(' ', f)
            print(out)
            return 1
        print('Latin-1 LFN round-trip PASS: accented names convert losslessly '
              'as UTF-8, open by converted name, content intact; '
              'CJK and plain 8.3 controls unchanged.')
        return 0


if __name__ == '__main__':
    sys.exit(main())
