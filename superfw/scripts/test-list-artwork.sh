#!/usr/bin/env bash
# List-view artwork compositing: the art must be the topmost element with no
# opaque backing, so transparent pixels keep the list background (including
# the selection bar) and opaque pixels cover it.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import os
import sys
source = Path(os.environ.get("MENU_SOURCE", sys.argv[1])).read_text()
def function(signature):
    start = source.index(signature)
    while ';' in source[start:source.index('{', start)]:
        start = source.index(signature, start + len(signature))
    end = source.index('\n}', start) + 2
    return source[start:end]
preamble = r'''
#include <assert.h>
#include <string.h>
#include "artwork.h"
#define SCREEN_WIDTH 240
#define HI_COLOR 19
#define FT_COLOR 18
#define SELECTED_TEXT 236
static unsigned art_border_mode, art_rounded_corners;
static artwork_info preview_info;
static struct { uint16_t artwork_pixels[ARTWORK_MAX_PIXELS / 2]; } preview_storage;
#define sdr_state (&preview_storage)
'''
tests = r'''
int main(void) {
  static uint8_t frame[240 * 160], before[240 * 160];
  enum { BG_A = 17, BG_B = 18, BAR = 19, ART = 200 };
  /* Alternating list rows with a selection bar band across rows 36..51. */
  for (unsigned y = 0; y < 160; ++y)
    for (unsigned x = 0; x < 240; ++x)
      frame[y * 240 + x] = (y >= 36 && y < 52) ? BAR : ((y & 1) ? BG_B : BG_A);
  memcpy(before, frame, sizeof(frame));
  /* 120x80 transparent art at (120,40): pairs 0 are transparent, others opaque. */
  preview_info = (artwork_info){120, 80, true, false};
  for (unsigned y = 0; y < 80; ++y)
    for (unsigned x = 0; x < 120; x += 2)
      preview_storage.artwork_pixels[(y * 120 + x) / 2] =
          ((x & 2) ? (ART | (ART << 8)) : 0);
  render_list_artwork(frame, 120, 40);
  for (unsigned y = 0; y < 80; ++y) {
    unsigned fy = 40 + y;
    for (unsigned x = 0; x < 120; ++x) {
      unsigned fx = 120 + x;
      uint8_t got = frame[fy * 240 + fx];
      if (x & 2) assert(got == ART);  /* Opaque art covers the bar. */
      else assert(got == before[fy * 240 + fx]);  /* Transparent art keeps it. */
    }
  }
  /* Selection bar stays visible through transparent art and background
     outside the art rect is untouched. */
  assert(frame[36 * 240 + 120] == BAR && frame[40 * 240 + 120] == BAR);
  for (unsigned y = 0; y < 160; ++y)
    for (unsigned x = 0; x < 240; ++x)
      if (y < 40 || y >= 120 || x < 120 || x >= 240)
        assert(frame[y * 240 + x] == before[y * 240 + x]);
  return 0;
}
'''
Path(sys.argv[2]).write_text(
    preamble + function('static bool thumb_pixel_visible(') + '\n' +
    function('static void thumb_corner_transfer(') + '\n' +
    function('static bool thumb_rounded_for(') + '\n' +
    function('static uint8_t art_border_color(') + '\n' +
    function('static void thumb_draw_border(') + '\n' +
    function('static void render_list_artwork(') + '\n' + tests)
PY
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie -g \
  -I "$root/src" "$tmp/test.c" "$root/src/artwork.c" -o "$tmp/test"
"$tmp/test"
printf 'List artwork compositing: transparent pixels keep the selection bar, opaque pixels cover it.\n'
