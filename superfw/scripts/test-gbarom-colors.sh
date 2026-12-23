#!/usr/bin/env bash
# GBA load popup: text on the selection fill must use the contrast-aware
# colour on every page (Info action row, Load options, Patch options).
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text()
def function(signature):
    start = source.index(signature)
    while ';' in source[start:source.index('{', start)]:
        start = source.index(signature, start + len(signature))
    end = source.index('\n}', start) + 2
    return source[start:end]
parts = [
    function('static uint8_t selection_text_color('),
    function('static uint8_t popup_row_text('),
    function('static void render_gba_action('),
    function('static const char *render_gbarom_patching('),
    function('static const char *render_gbarom_loading('),
]
Path(sys.argv[2]).write_text(r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define npf_snprintf snprintf
#define SCREEN_WIDTH 240
#define FT_COLOR 18
#define FG_COLOR 16
#define HI_COLOR 19
#define SELECTED_TEXT 236
#define THEME_DSSMM_LIGHT 6
static volatile uint16_t palette[256];
#define MEM_PALETTE palette
static unsigned menu_theme = THEME_DSSMM_LIGHT;
static unsigned lang_id;
static const char *msgs[1][512];
#define MSG_GBALOAD_MPATCH 0
#define MSG_DEFS_PATCH 1
#define MSG_PATCH_TYPE0 2
#define MSG_PATCH_TYPE_I0 3
#define MSG_LOADER_ST_I0 4
#define MSG_INGAME_I 5
#define MSG_PATCHRTC_I 6
#define MSG_PATCHE_I 7
#define MSG_LOADER_LOADP_I0 8
#define MSG_LOADER_SAVEP_I0 9
#define MSG_CHEATSDIS_I 170
#define MSG_CHEATSNOA_I 171
#define MSG_REMEMB_I 172
#define GBALoadPatch 0
#define GBASavePatch 1
#define GBAInGameMen 2
#define GBARTCPatch 3
#define GBAPatchGen 4
#define GBALdSetLoadP 0
#define GBALdSetSaveP 1
#define GBALdSetCheats 3
#define GBALdRemember 4
#define MSG_LOADER_SAVET 10
#define MSG_LOADER_ST0 11
#define MSG_LOADER_MENU 20
#define MSG_KNOB_ENABLED 21
#define MSG_KNOB_DISABLED 22
#define MSG_LOADER_RTCE 30
#define MSG_LOADER_PTCH 40
#define MSG_GBALOAD_OPTS 50
#define MSG_LOADER_LOADP 60
#define MSG_LOADER_LOADP0 61
#define MSG_LOADER_SAVEP 70
#define MSG_LOADER_SAVEP0 71
#define MSG_DEF_RTCVAL 80
#define MSG_SETT_LDCHT 90
#define MSG_SETT_REMEMB 100
#define MSG_LOAD_GBA 110
typedef struct { int patch_type; bool use_dsaving, ingame_menu_enabled, rtc_patch_enabled; } t_load_gba_info;
typedef struct { int sram_load_type, sram_save_type; uint32_t rtcval; bool use_cheats, cheats_found; } t_load_gba_lcfg;
typedef struct { int8_t year, month, day, hour, min, sec; } t_dec_date;
static void timestamp2date(uint32_t ts, t_dec_date *out) { (void)ts; memset(out, 0, sizeof(*out)); }
#define ICON_DISK 0
static bool enable_cheats;
typedef struct { unsigned y; uint8_t color; } rec_t;
static rec_t recs[128];
static unsigned nrec;
static void record(unsigned y, uint8_t color) {
  if (nrec < 128) { recs[nrec].y = y; recs[nrec].color = color; ++nrec; }
}
static uint8_t first_color(unsigned y) {
  for (unsigned i = 0; i < nrec; ++i) if (recs[i].y == y) return recs[i].color;
  return 0xff;
}
static void draw_text_ovf_color(const char *t, volatile uint8_t *f, unsigned x,
                                unsigned y, unsigned m, uint8_t c) {
  (void)t; (void)f; (void)x; (void)m; record(y, c);
}
static void draw_central_text_ovf_color(const char *t, volatile uint8_t *f, unsigned x,
                                       unsigned y, unsigned m, uint8_t c) {
  (void)t; (void)f; (void)x; (void)m; record(y, c);
}
static void draw_central_text_color(const char *t, volatile uint8_t *f, unsigned x,
                                    unsigned y, uint8_t c) {
  (void)t; (void)f; (void)x; record(y, c);
}
static void draw_central_text_ovf(const char *t, volatile uint8_t *f, unsigned x,
                                  unsigned y, unsigned m) {
  (void)t; (void)f; (void)x; (void)y; (void)m;
}
static void draw_text_ovf(const char *t, volatile uint8_t *f, unsigned x,
                          unsigned y, unsigned m) {
  (void)t; (void)f; (void)x; (void)y; (void)m;
}
static void draw_rightj_text(const char *t, volatile uint8_t *f, unsigned x, unsigned y) {
  (void)t; (void)f; (void)x; (void)y;
}
static void draw_menu_selection(volatile uint8_t *f, unsigned y, unsigned l, unsigned r) {
  (void)f; (void)y; (void)l; (void)r;
}
static void draw_box_outline(volatile uint8_t *f, unsigned l, unsigned r, unsigned t,
                             unsigned b, uint8_t c) {
  (void)f; (void)l; (void)r; (void)t; (void)b; (void)c;
}
static void render_icon(unsigned x, unsigned y, unsigned icon) { (void)x; (void)y; (void)icon; }
static const char *ds_maybe_strip(bool ds, const char *text, char *tmp, unsigned n) {
  (void)ds; (void)tmp; (void)n; return text;
}
''' + '\n'.join(parts) + r'''
static void check_rows(const char *label, unsigned selector) {
  for (unsigned row = 0; row < 5; ++row)
    assert(first_color(44 + 18 * row) ==
           (row == selector ? SELECTED_TEXT : FT_COLOR));
  (void)label;
}
int main(void) {
  static uint8_t frame[240 * 160];
  palette[HI_COLOR] = 0x0010;  /* dark accent */
  assert(selection_text_color() == SELECTED_TEXT);
  menu_theme = THEME_DSSMM_LIGHT;
  t_load_gba_info info = {0};
  for (int selector = 0; selector < 5; ++selector) {
    nrec = 0;
    (void)render_gbarom_patching(frame, &info, selector);
    check_rows("patch", (unsigned)selector);
  }
  t_load_gba_lcfg cfg = {0};
  for (int selector = 0; selector < 5; ++selector) {
    nrec = 0;
    (void)render_gbarom_loading(frame, &cfg, false, selector);
    check_rows("load", (unsigned)selector);
  }
  nrec = 0;
  render_gba_action(frame, "Load GBA", true);
  assert(first_color(134) == SELECTED_TEXT);
  /* Dark theme keeps its box-outline selection and normal text colour. */
  menu_theme = 0;
  nrec = 0;
  (void)render_gbarom_patching(frame, &info, 2);
  for (unsigned row = 0; row < 5; ++row) assert(first_color(44 + 18 * row) == FT_COLOR);
  /* A bright accent keeps the normal text colour on the fill. */
  palette[HI_COLOR] = 0x7fff;
  assert(selection_text_color() == FT_COLOR);
  return 0;
}
''')
PY
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'GBA load popup: selected rows use contrast-aware text on every page.\n'
