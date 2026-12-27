#!/usr/bin/env bash
# Focused host check for the NOR write/delete panel artwork staging:
#  - the idle VRAM scratch is reset to the transparent sentinel before
#    staging, so a marked (transparent) thumbnail leaves the panel
#    background untouched instead of leaking stale scratch pixels;
#  - opaque thumbnails are still copied to the screen for both the
#    96x64 and 64x64 staging paths.
# The production staging/draw functions are extracted from
# source/ezkernelnew.c; the VRAM scratch and VideoBuffer are host arrays.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

python3 - "$root/source/ezkernelnew.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()

def extract(signature):
    start = source.index(signature)
    end = source.index('\n}', start) + 2
    return source[start:end]

signatures = [
    'static void nor_write_art_reset(void)',
    'static void Launcher_DrawScaledThumbTo(const u16 *src, int src_w, int src_h,',
    'static void nor_write_art_stage(const u16 *pixels, unsigned width, unsigned height)',
    'void Launcher_DrawNorWriteArt(void)',
]
functions = [extract(signature) for signature in signatures]

prelude = '''#include <assert.h>
#include <stdint.h>
#include <stdio.h>

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define LAUNCHER_THUMB_TRANSPARENT_SENTINEL 0x8000
#define LAUNCHER_NOR_WRITE_ART art_scratch
#define LAUNCHER_NOR_WRITE_ART_STRIDE 96
#define VideoBuffer video_buffer
static u16 art_scratch[96*64];
static u16 video_buffer[240*160];
static u8 nor_write_art_ready;
static unsigned nor_write_art_w, nor_write_art_h;
'''

forward = '''static void Launcher_DrawScaledThumbTo(const u16 *src, int src_w, int src_h,
\tu16 *dst, int dst_stride, int x, int y, int w, int h);
'''

postamble = '''static void check_opaque(const u16 *pixels, unsigned width, unsigned height,
\tu16 expected)
{
\tunsigned i;
\tnor_write_art_stage(pixels, width, height);
\tassert(nor_write_art_ready == 1);
\tLauncher_DrawNorWriteArt();
\t/* Every destination pixel must come from the staged opaque art. */
\t{
\t\tu16 *dst = video_buffer + 47*240 + 36 + (168 - nor_write_art_w) / 2;
\t\tfor(i = 0; i < nor_write_art_h; i++)
\t\t\tfor(unsigned col = 0; col < nor_write_art_w; col++)
\t\t\t\tassert(dst[i*240 + col] == expected);
\t}
}

static void check_transparent(void)
{
\tu16 pixels[4];
\tunsigned i;
\tu16 *dst;
\tfor(i = 0; i < 4; i++)
\t\tpixels[i] = LAUNCHER_THUMB_TRANSPARENT_SENTINEL;
\tnor_write_art_stage(pixels, 2, 2);
\tassert(nor_write_art_ready == 1);
\tdst = video_buffer + 47*240 + 36 + (168 - nor_write_art_w) / 2;
\t/* Reset the destination rectangle so the check is independent of
\t   earlier opaque stages. */
\tfor(unsigned row = 0; row < nor_write_art_h; row++)
\t\tfor(unsigned col = 0; col < nor_write_art_w; col++)
\t\t\tdst[row*240 + col] = 0x1111;
\tLauncher_DrawNorWriteArt();
\t/* Every destination pixel must keep its pre-existing value. */
\tfor(unsigned row = 0; row < nor_write_art_h; row++)
\t\tfor(unsigned col = 0; col < nor_write_art_w; col++)
\t\t\tassert(dst[row*240 + col] == 0x1111);
}

int main(void) {
\tunsigned i;
\tfor(i = 0; i < sizeof(video_buffer)/sizeof(video_buffer[0]); i++)
\t\tvideo_buffer[i] = 0x1111;

\t/* 64x64 (square) path: opaque art is drawn. */
\t{
\t\tu16 pixels[4];
\t\tfor(i = 0; i < 4; i++)
\t\t\tpixels[i] = 0x0042;
\t\tcheck_opaque(pixels, 2, 2, 0x0042);
\t}

\t/* 2x1 (non-square) path: 96x64 art is drawn. */
\t{
\t\tu16 pixels[2];
\t\tfor(i = 0; i < 2; i++)
\t\t\tpixels[i] = 0x0042;
\t\tcheck_opaque(pixels, 2, 1, 0x0042);
\t}

\t/* Fully transparent thumbnails leave the panel background. */
\tcheck_transparent();
\tputs("NOR write art staging keeps transparent pixels on the panel background.");
\treturn 0;
}
'''

out = prelude + '\n' + forward + '\n' + '\n'.join(functions) + '\n' + postamble
Path(sys.argv[2]).write_text(out)
PY

gcc -std=c99 -O2 -Wall -Wextra -Werror "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
