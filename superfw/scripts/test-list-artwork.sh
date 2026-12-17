#!/usr/bin/env bash
# List-view artwork layering: the art rectangle is the top layer. Rows are
# clipped around it (DE parity), so the selection bar, names, sizes and the
# selection underline never show through the art's transparent canvas; the
# art itself still composites over the list background.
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
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "artwork.h"
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 160
#define HI_COLOR 19
#define FT_COLOR 18
#define FG_COLOR 16
#define SELECTED_TEXT 236
#define MAX_FN_LEN 256
#define AM_DIR 0x10
#define ICON_HFOLDER 1
#define ICON_HFILE 2
#define ICON_FOLDER 3
#define MSG_BROW_EMPTY 0
#define BROWSER_ROWS 7
#define BROWSER_ROW_TOP 20
#define THEME_DSSMM_LIGHT 6
#define dup8(x) ((x)|((x)<<8))

static unsigned menu_theme;
static unsigned art_border_mode, art_rounded_corners, art_position;
static artwork_info preview_info;
static bool artwork_cached, artwork_valid;
static unsigned artwork_cached_mode, artwork_mode = 1;
static char artwork_rom[MAX_FN_LEN];
static const char *msgs[1][1];
static unsigned lang_id;
static bool clean_list;
static uint8_t *test_frame;

typedef struct { char fname[MAX_FN_LEN]; unsigned attr; unsigned filesize; bool isdir; } t_centry;
struct sdr_state_t {
  t_centry *filefilter[64];
  uint16_t artwork_pixels[ARTWORK_MAX_PIXELS / 2];
  uint8_t artwork_bmp_buffer[ARTWORK_BMP_MAX_SIZE];
};
static struct sdr_state_t storage;
#define sdr_state (&storage)
static struct {
  unsigned anim_state;
  struct { int selector, seloff, dispentries; char cpath[MAX_FN_LEN]; } browser;
} smenu;

static void dma_memset16(volatile void *dst, uint16_t value, uint16_t halfwords) {
  volatile uint16_t *d = dst;
  while (halfwords--) *d++ = value;
}
static int npf_snprintf(char *out, size_t n, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt);
  int r = vsnprintf(out, n, fmt, ap);
  va_end(ap); return r;
}
static void strbcpy(char *dst, const char *src, size_t n) {
  strncpy(dst, src, n); dst[n - 1] = 0;
}
/* Marks the artwork rectangle with even columns transparent and odd opaque. */
static bool fake_art_load(unsigned mode, artwork_info *info) {
  (void)mode;
  *info = (artwork_info){120, 80, true, false};
  for (unsigned y = 0; y < 80; ++y)
    for (unsigned x = 0; x < 120; x += 2)
      sdr_state->artwork_pixels[(y * 120 + x) / 2] = (uint16_t)(200 << 8);
  return true;
}
static bool artwork_load(const char *p, unsigned mode, uint8_t *px, size_t cap,
                         uint8_t *bmp, size_t bcap, artwork_info *info) {
  (void)p; (void)px; (void)cap; (void)bmp; (void)bcap; return fake_art_load(mode, info);
}
static bool artwork_load_directory(const char *p, unsigned mode, uint8_t *px, size_t cap,
                                   uint8_t *bmp, size_t bcap, artwork_info *info) {
  return artwork_load(p, mode, px, cap, bmp, bcap, info);
}
static void render_icon(unsigned x, unsigned y, unsigned icon) {
  (void)icon; ((uint8_t *)__frame)[y * 240 + x] = 40;
}
static void render_icon_trans(unsigned x, unsigned y, unsigned icon) {
  (void)icon;
  for (unsigned i = 0; i < 16 && x + i < 240; ++i) ((uint8_t *)__frame)[y * 240 + x + i] = 41;
}
static void draw_rightj_text(const char *t, volatile uint8_t *f, unsigned x, unsigned y) {
  (void)t;
  for (unsigned i = 16; i-- && x > 16;) f[(y + 6) * 240 + --x] = 31;
}
static void draw_text_ovf(const char *t, volatile uint8_t *f, unsigned x, unsigned y, unsigned maxw) {
  (void)t;
  for (unsigned i = 0; i < maxw && x + i < 240; ++i) f[(y + 8) * 240 + x + i] = 30;
}
static void draw_text_ovf_rotate(const char *t, volatile uint8_t *f, unsigned x, unsigned y, unsigned maxw, unsigned *a) {
  (void)a; draw_text_ovf(t, f, x, y, maxw);
}
static void draw_text_leftovf(const char *t, volatile uint8_t *f, unsigned x, unsigned y, unsigned maxw) {
  for (unsigned i = 0; i < maxw && t[i] && x + i < 240; ++i) f[y * 240 + x + i] = 33;
}
static void draw_central_text(const char *t, volatile uint8_t *f, unsigned x, unsigned y) {
  (void)t; (void)f; (void)x; (void)y;
}
static void human_size(char *out, size_t n, unsigned v) { (void)v; snprintf(out, n, "1M"); }
static unsigned font_width(const char *t) { return (unsigned)strlen(t) * 6; }
static int ishidden(const t_centry *e) { (void)e; return 0; }
static unsigned guessicon(const char *n) { (void)n; return 0; }
static void clean_display_name(char *o, size_t n, const char *s) { snprintf(o, n, "%s", s); }
'''

tests = r'''
int main(void) {
  static t_centry entries[7];
  static uint8_t frame[240 * 160];
  enum { BG = 0x10, BAR = 19, ART = 200, TEXT = 30, SIZE = 31, UNDERLINE = 41 };
  for (unsigned i = 0; i < 7; ++i) {
    snprintf(entries[i].fname, sizeof(entries[i].fname), "GAME%u.GBA", i);
    entries[i].attr = 0; entries[i].filesize = 0x10000; entries[i].isdir = false;
    storage.filefilter[i] = &entries[i];
  }
  strcpy(smenu.browser.cpath, "/GAMES/");
  smenu.browser.dispentries = 7; smenu.browser.seloff = 0; smenu.browser.selector = 3;
  artwork_mode = 1; artwork_cached = false; artwork_valid = false;
  artwork_cached_mode = 0; art_position = 0; menu_theme = 0;
  test_frame = frame;

  /* Selected row 3 (y=68..83) crosses the 120x80 art at (120,40). */
  memset(frame, BG, sizeof(frame));
  render_browser_list(frame);

  /* The art owns its rectangle: transparent columns keep the list
     background, opaque columns are the art, and no row content (bar,
     name, size, underline) is painted underneath. */
  for (unsigned y = 40; y < 120; ++y)
    for (unsigned x = 0; x < 120; ++x) {
      uint8_t got = frame[y * 240 + 120 + x];
      assert(got == ((x & 1) ? ART : BG));
    }
  for (unsigned y = 40; y < 120; ++y)
    for (unsigned x = 120; x < 240; ++x) {
      uint8_t got = frame[y * 240 + x];
      assert(got != BAR && got != TEXT && got != SIZE && got != UNDERLINE);
    }

  /* The bar is still drawn on the selected row left of the art, the name
     still renders left of it, and rows above the art keep their size text. */
  assert(frame[69 * 240 + 50] == BAR);
  assert(frame[(68 + 8) * 240 + 50] == TEXT);
  assert(frame[(20 + 6) * 240 + 230] == SIZE);

  /* Control: with the selection on row 0 the bar spans the full width and
     the size text keeps its right-aligned position. */
  smenu.browser.selector = 0;
  memset(frame, BG, sizeof(frame));
  render_browser_list(frame);
  assert(frame[21 * 240 + 200] == BAR && frame[21 * 240 + 239] == BAR);
  assert(frame[(20 + 6) * 240 + 230] == SIZE);
  return 0;
}
'''

Path(sys.argv[2]).write_text(
    preamble + function('static void draw_menu_selection(') + '\n' +
    function('static bool thumb_pixel_visible(') + '\n' +
    function('static void thumb_corner_transfer(') + '\n' +
    function('static bool thumb_rounded_for(') + '\n' +
    function('static uint8_t art_border_color(') + '\n' +
    function('static void thumb_draw_border(') + '\n' +
    function('static void render_list_artwork(') + '\n' +
    function('static void render_browser_list(') + '\n' + tests)
PY
# __frame lets the row stubs mimic painting without threading the frame pointer.
# Production browser types (int selector/seloff) mix with unsigned row loops;
# the firmware build does not enable -Wsign-compare.
gcc -std=c11 -Wall -Wextra -Werror -Wno-sign-compare -fsanitize=address,undefined -fno-pie -no-pie -g \
  -D__frame='(test_frame)' \
  -I "$root/src" "$tmp/test.c" "$root/src/artwork.c" -o "$tmp/test"
"$tmp/test"
printf 'List artwork layering: art rectangle is protected from bar/text/size, transparent canvas keeps the background.\n'
