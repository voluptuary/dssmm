#!/usr/bin/env python3
"""PLUG-over-builtin priority in the lane's Check_file_type resolver.

Extracts the real resolver from the lane kernel, compiles it on the
host with a mock f_stat backed by a staged set of /SYSTEM/PLUG paths,
and asserts: a staged PLUG/<ext>.bin/.gba/.mb/.mbz wins (types 4-7)
for every built-in extension, and with nothing staged the built-in
types are returned unchanged.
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
SRC = KSRC.read_text(errors='ignore')
IS_AIR = 'air_plugin' in SRC and 'ezfair' in str(KSRC)
BUILTIN = ({'mp3': 13, 'nes': 3, 'pce': 10, 'agv': 11, 'a26': 9, 'ngp': 0xff}
           if IS_AIR else
           {'mp3': 15, 'nes': 8, 'pce': 12, 'agv': 10, 'a26': 11, 'ngp': 14})
# AIR has no embedded NGPGBA (type 0xff without PLUG); DE/Omega/BLUE do.


def extract_function(src: str) -> str:
    m = re.search(r'(?:static\s+)?u32\s+Check_file_type\([^)]*\)\s*\{', src)
    assert m, 'Check_file_type definition not found'
    i = src.index('{', m.start())
    depth = 0
    j = i
    instr = inchr = esc = False
    while j < len(src):
        c = src[j]
        if instr:
            if esc:
                esc = False
            elif c == '\\':
                esc = True
            elif c == '"':
                instr = False
        elif inchr:
            if esc:
                esc = False
            elif c == '\\':
                esc = True
            elif c == "'":
                inchr = False
        else:
            if c == '"':
                instr = True
            elif c == "'":
                inchr = True
            elif c == '{':
                depth += 1
            elif c == '}':
                depth -= 1
                if depth == 0:
                    break
        j += 1
    fn = src[m.start():j + 1]
    # normalize linkage/const for host compile
    fn = fn.replace('static u32 Check_file_type', 'u32 Check_file_type')
    fn = fn.replace('(const TCHAR *pfilename)', '(TCHAR *pfilename)')
    return fn


HARNESS = r'''
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
typedef char TCHAR;
typedef unsigned int u32;
#define FR_OK 0
typedef unsigned int UINT;
typedef void FILINFO_;
static char plugin[100];
static char air_plugin[100];
static const char *staged[32];
static int staged_n;
int f_stat(const char *path, void *info) {
    (void)info;
    for (int i = 0; i < staged_n; i++)
        if (!strcasecmp(path, staged[i])) return 0;  /* FR_OK */
    return 4;  /* FR_NO_FILE */
}
u32 Check_file_type(TCHAR *pfilename);
int main(void) {
    struct { const char *file; const char *stage; unsigned want; } cases[] = {
        {"x.mp3", "/SYSTEM/PLUG/mp3.gba", 5},
        {"x.MP3", "/SYSTEM/PLUG/mp3.gba", 5},
        {"x.nes", "/SYSTEM/PLUG/nes.mb", 6},
        {"x.pce", "/SYSTEM/PLUG/pce.bin", 4},
        {"x.agv", "/SYSTEM/PLUG/agv.gba", 5},
        {"x.a26", "/SYSTEM/PLUG/a26.mbz", 7},
        {"x.ngp", "/SYSTEM/PLUG/ngp.gba", 5},
        {"x.sms", "/SYSTEM/PLUG/sms.gba", 5},
        {"x.jpg", "/SYSTEM/PLUG/jpg.gba", 5},
        {"x.mp3", "", BUILTIN_MP3},
        {"x.nes", "", BUILTIN_NES},
        {"x.pce", "", BUILTIN_PCE},
        {"x.agv", "", BUILTIN_AGV},
        {"x.a26", "", BUILTIN_A26},
        {"x.ngc", "", BUILTIN_NGP},
        {"x.gba", "", 0},
        {"x.gbc", "", 0xff},
        {"x.gbc", "/SYSTEM/PLUG/gbc.gba", 5},
        {"x.gb", "", 0xff},
        {"x.GB", "/SYSTEM/PLUG/gb.gba", 5},
        {"x.unknown", "/SYSTEM/PLUG/unknown.gba", 5},
        {"x.unknown", "", 0xFF},
    };
    int fails = 0;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        staged_n = 0;
        if (cases[i].stage[0]) staged[staged_n++] = cases[i].stage;
        char name[64];
        strcpy(name, cases[i].file);
        unsigned got = Check_file_type(name);
        if (got != cases[i].want) {
            printf("FAIL %s stage=%s got=%u want=%u\n", cases[i].file,
                   cases[i].stage, got, cases[i].want);
            fails++;
        }
    }
    printf(fails ? "FAILURES %d\n" : "ALL OK\n", fails);
    return fails != 0;
}
'''


def main() -> int:
    fn = extract_function(SRC)
    prelude = HARNESS.split('u32 Check_file_type(TCHAR *pfilename);')[0]
    body = HARNESS.split('u32 Check_file_type(TCHAR *pfilename);', 1)[1]
    harness = prelude + fn + '\nu32 Check_file_type(TCHAR *pfilename);' + body
    for name, val in (('BUILTIN_MP3', BUILTIN['mp3']), ('BUILTIN_NES', BUILTIN['nes']),
                      ('BUILTIN_PCE', BUILTIN['pce']), ('BUILTIN_AGV', BUILTIN['agv']),
                      ('BUILTIN_A26', BUILTIN['a26']), ('BUILTIN_NGP', BUILTIN['ngp'])):
        harness = harness.replace(name, str(val))
    with tempfile.TemporaryDirectory(prefix='plugin-priority-') as td:
        td = Path(td)
        (td / 'harness.c').write_text(harness)
        exe = td / 'harness'
        subprocess.run(['gcc', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter',
                        '-Wno-unused-variable', str(td / 'harness.c'), '-o', str(exe)],
                       check=True)
        out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
    if 'ALL OK' not in out:
        print(out)
        return 1
    print('PLUG-priority resolver PASS: staged PLUG files win per extension; '
          'built-ins unchanged when no PLUG file is staged.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
