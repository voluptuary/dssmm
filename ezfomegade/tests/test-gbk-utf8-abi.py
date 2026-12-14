#!/usr/bin/env python3
"""GBK -> UTF-8 ABI conversion helper, compiled from the real kernel source.

Extracts Launcher_GbkToUtf8Bounded (AIR: Air_GbkToUtf8Bounded) from the
lane kernel, compiles it on the host against the lane's ffunicode.c,
and asserts: ASCII identity, CJK GBK -> UTF-8, existing GBK Latin
(e-acute) -> UTF-8, private-pair Latin-1 (AE ligature from the
2026-12-14 Latin-1 filename fix) -> UTF-8, clean truncation at small
caps, and a dangling GBK lead byte at end of input stops cleanly.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
KERNELS = sorted(ROOT.rglob('ezkernelnew.c')) + sorted(ROOT.rglob('ezbluekernel.c'))
assert KERNELS, 'kernel source not found'
KSRC = KERNELS[0]
FFDIRS = sorted(ROOT.rglob('ffunicode.c'))
FFDIR = next(p.parent for p in FFDIRS if p.parent.name in ('ff15', 'ff16', 'fatfs'))


def extract_function(src: str, name: str) -> str:
    m = re.search(r'static u32 %s\(const char \*src, char \*dst, u32 cap\)\n?\{' % name, src)
    assert m, name
    depth = 0
    i = src.index('{', m.start())
    j = i
    while True:
        c = src[j]
        if c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                break
        j += 1
    return src[m.start():j + 1]


def main() -> int:
    src = KSRC.read_text(errors='ignore')
    helper = None
    for name in ('Launcher_GbkToUtf8Bounded', 'Air_GbkToUtf8Bounded'):
        if name in src:
            helper = extract_function(src, name)
            break
    assert helper, 'GBK->UTF8 helper not found in kernel source'
    harness = r'''
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t u32;
typedef unsigned short WCHAR;
typedef unsigned short WORD;
typedef uint32_t DWORD;
WCHAR ff_oem2uni(WCHAR, WORD);
static void run(const unsigned char *in, unsigned cap, const char *label) {
    static char out[512];
    memset(out, 0xAA, sizeof(out));
    unsigned n = HELPER(in, out, cap);
    printf("%s len=%u hex=", label, n);
    for (unsigned i = 0; i < n; i++) printf("%02X", (unsigned char)out[i]);
    printf(" nul=%d\n", out[n] == '\0');
}
int main(void) {
    static const unsigned char deep[] = "/Music/Tool/\xF8\xC1" "nima/13 \xF8\xC1" "nema.mp3";
    static const unsigned char cjk[] = "\xD6\xD0\xCE\xC4.gba";
    static const unsigned char eacute[] = "Caf\xA8\xA6.gba";
    static const unsigned char dangling[] = "abc\xF8";
    run((const unsigned char *)"", 64, "empty");
    run((const unsigned char *)"/PLAIN/TEST.GBA", 64, "ascii");
    run(deep, 256, "deep-ae");
    run(cjk, 64, "cjk");
    run(eacute, 64, "eacute");
    run(deep, 16, "deep-trunc16");
    run(deep, 12, "deep-trunc12");
    run(dangling, 64, "dangling");
    run((const unsigned char *)"abc", 1, "cap1");
    return 0;
}
'''.replace('HELPER', 'Launcher_GbkToUtf8Bounded' if 'Launcher_GbkToUtf8Bounded' in src else 'Air_GbkToUtf8Bounded')
    with tempfile.TemporaryDirectory(prefix='gbk-utf8-abi-') as td:
        td = Path(td)
        (td / 'harness.c').write_text(
            harness.split('static void run')[0] + helper + '\nstatic void run' +
            harness.split('static void run', 1)[1])
        exe = td / 'harness'
        subprocess.run(['gcc', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter',
                        '-I', str(FFDIR), str(td / 'harness.c'),
                        str(FFDIR / 'ffunicode.c'), '-o', str(exe)], check=True)
        out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
    got = {}
    for line in out.splitlines():
        parts = dict(kv.split('=', 1) for kv in line.split()[1:] if '=' in kv)
        got[line.split()[0]] = (int(parts['len']), bytes.fromhex(parts['hex']), parts['nul'] == '1')

    def expect(label, want: bytes):
        n, data, nul = got[label]
        assert nul and n == len(data) == len(want) and data == want, (label, data, want)

    expect('empty', b'')
    expect('ascii', b'/PLAIN/TEST.GBA')
    expect('deep-ae', '/Music/Tool/Ænima/13 Ænema.mp3'.encode('utf-8'))
    expect('cjk', '中文.gba'.encode('utf-8'))
    expect('eacute', 'Café.gba'.encode('utf-8'))
    expect('dangling', b'abc')
    expect('cap1', b'')
    # truncation never splits a UTF-8 sequence: decoded output must be
    # valid UTF-8 and a prefix of the full conversion.
    full = '/Music/Tool/Ænima/13 Ænema.mp3'.encode('utf-8')
    for label in ('deep-trunc16', 'deep-trunc12'):
        n, data, nul = got[label]
        assert nul and full.startswith(data) and len(data) < len(full), (label, data)
        data.decode('utf-8')  # raises if split
    print('GBK->UTF-8 ABI conversion PASS (deep accented path, CJK, existing '
          'Latin, clean truncation).')
    return 0


if __name__ == '__main__':
    sys.exit(main())
