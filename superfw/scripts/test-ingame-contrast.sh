#!/usr/bin/env bash
# In-game menu: selected-row text must contrast with every theme/accent fill.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 "$root/res/messages.py" h menu > "$tmp/menu_messages.h"
python3 - "$root/src/ingame_menu.c" "$root/src/settings.c" "$tmp/menu_messages.h" "$tmp/test.c" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text()
settings = Path(sys.argv[2]).read_text()
messages = Path(sys.argv[3]).read_text()
m0 = messages.index('enum TranslationID {')
m1 = messages.index('\n};', m0) + 3
translation_enum = messages[m0:m1]

def function(signature):
    start = source.index(signature)
    while ';' in source[start:source.index('{', start)]:
        start = source.index(signature, start + len(signature))
    return source[start:source.index('\n}', start) + 2]

# Read the production theme and accent tables so the test covers every choice.
t0 = settings.index('const t_theme_colors themes[')
t1 = settings.index('\n};', t0)
theme_lines = [line for line in settings[t0:t1].splitlines() if 'RGB2GBA(' in line]
themes = [[int(v, 16) for v in re.findall(r'RGB2GBA\(0x([0-9A-Fa-f]+)\)', line)]
          for line in theme_lines]
assert len(themes) == 8 and all(len(row) == 6 for row in themes)
a0 = settings.index('static const uint16_t accent_colors[')
a1 = settings.index('\n};', a0)
accent_lines = [line for line in settings[a0:a1].splitlines() if 'RGB2GBA(' in line]
accents = [[int(v, 16) for v in re.findall(r'RGB2GBA\(0x([0-9A-Fa-f]+)\)', line)]
           for line in accent_lines]
assert len(accents) == 6 and all(len(row) == 2 for row in accents)

def c_rows(rows):
    return ',\n'.join('  {' + ', '.join('0x%06xU' % value for value in row) + '}' for row in rows)

parts = [
    function('static uint16_t selection_text_palette('),
    function('static unsigned menu_row_color('),
    function('void draw_main_menu('),
    function('void draw_reset_menu('),
    function('void draw_save_menu('),
    function('void draw_rtc_menu('),
    function('void draw_cheats_menu('),
    function('void draw_states_menu('),
    function('void setup_video_frame('),
]

Path(sys.argv[4]).write_text(r'''
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "cheats.h"

''' + translation_enum + r'''

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 160
#define FG_COLOR 16
#define BG_COLOR 17
#define HI_COLOR 18
#define SH_COLOR 19
#define BL_COLOR 20
#define SEL_TEXT_COLOR 21
#define ICON_PAL 128
#define DISK_ICON 1
#define DISK_ICON_DISABLED 2
#define MEM_ICON 3
#define MEM_ICON_DISABLED 4
#define IGM_FONT_PALETTE_SLOT 5
#define NOSELBAR 240
#define THREEDOTS_WIDTH 9
#define dup8(x) ((x) | ((x) << 8))
#define dup16(x) ((uint32_t)(x) | ((uint32_t)(x) << 16))
#define npf_snprintf snprintf

typedef struct { int8_t year, month, day, hour, min, sec; } t_dec_date;

static const uint32_t theme_rgb[8][6] = {
''' + c_rows(themes) + r'''
};
static const uint32_t accent_rgb[6][2] = {
''' + c_rows(accents) + r'''
};

static const char *msgs[1][512];
static struct { const char *msg; } popup;
static unsigned copt, selbarpos, ingame_menu_lang;
static bool has_rtc_support;
static int num_mem_savestates, num_dsk_savestates;
static int makepers, state_slot;
static t_dec_date rtc_date;
static unsigned rtc_speed;
static char savefile_pattern[256];
static uintptr_t cheat_base_addr;
static uint8_t memslot_valid[32], diskslot_valid[8];
static uint16_t ingame_menu_palette[8];
static uint8_t frame[SCREEN_WIDTH * SCREEN_HEIGHT];

typedef struct { unsigned y, color; int kind; } rec_t;
static rec_t recs[256];
static unsigned nrec;
static void record(int kind, unsigned y, unsigned color) {
  assert(nrec < sizeof(recs) / sizeof(recs[0]));
  recs[nrec++] = (rec_t){y, color, kind};
}
static void draw_text(const char *t, uint8_t *fb, unsigned x, unsigned y, unsigned color) {
  (void)t; (void)fb; (void)x; record(0, y, color);
}
static void draw_text_center(const char *t, uint8_t *fb, unsigned x, unsigned y, unsigned color) {
  (void)t; (void)fb; (void)x; record(1, y, color);
}
static void draw_text_ovf(const char *t, volatile uint8_t *fb, unsigned x, unsigned y,
                          unsigned maxw, unsigned color) {
  (void)t; (void)fb; (void)x; (void)maxw; record(2, y, color);
}
static void draw_text_ovf_rotate(const char *t, volatile uint8_t *fb, unsigned x, unsigned y,
                                 unsigned maxw, unsigned color) {
  (void)t; (void)fb; (void)x; (void)maxw; record(3, y, color);
}
static void draw_menu_selection(uint8_t *fb, unsigned y) { (void)fb; (void)y; }
static void draw_hline(uint8_t *fb, unsigned x, unsigned y, unsigned w, uint16_t col) {
  (void)fb; (void)x; (void)y; (void)w; (void)col;
}
static void draw_vline(uint8_t *fb, unsigned x, unsigned y, unsigned h, uint16_t col) {
  (void)fb; (void)x; (void)y; (void)h; (void)col;
}
static void draw_icon(uint8_t *fb, unsigned iconn, unsigned x, unsigned y) {
  (void)fb; (void)iconn; (void)x; (void)y;
}

/* Stubs for setup_video_frame. */
static volatile uint32_t reg_dispcnt, reg_bgcnt, reg_bldcnt, reg_bldalpha;
static volatile uint32_t reg_bghofs, reg_bgvofs, reg_bg2pa, reg_bg2pd;
static volatile uint32_t reg_bg2pb, reg_bg2pc, reg_bg2x, reg_bg2y;
#define REG_DISPCNT reg_dispcnt
#define REG_BGxCNT(n) reg_bgcnt
#define REG_BLDCNT reg_bldcnt
#define REG_BLDALPHA reg_bldalpha
#define REG_BGxHOFS(n) reg_bghofs
#define REG_BGxVOFS(n) reg_bgvofs
#define REG_BG2PA reg_bg2pa
#define REG_BG2PD reg_bg2pd
#define REG_BG2PB reg_bg2pb
#define REG_BG2PC reg_bg2pc
#define REG_BG2X reg_bg2x
#define REG_BG2Y reg_bg2y
static volatile uint16_t MEM_PALETTE[512];
static uint16_t MEM_OAM[512], MEM_VRAM_OBJS[128];
static const uint16_t menu_icons_pal[16];
static unsigned logo_palette_calls;
static void font_set_style(unsigned style) { (void)style; }
static void init_logo_palette(volatile uint16_t *pal) { (void)pal; logo_palette_calls++; }
static void memory_copy16(uint16_t *dst, const uint16_t *src, unsigned count) {
  (void)dst; (void)src; (void)count;
}
static void fast_mem_clr_256(void *addr, uint32_t value, unsigned count) {
  (void)addr; (void)value; (void)count;
}

static uint16_t rgb2gba(uint32_t c) {
  return (uint16_t)(((c & 0xF80000U) >> 19) | ((c & 0x00F800U) >> 6) | ((c & 0x0000F8U) << 7));
}
static double luminance(uint16_t color) {
  double channel[3];
  for (unsigned i = 0; i < 3; ++i) {
    unsigned value = (color >> (5 * i)) & 31;
    double x = (double)((value << 3) | (value >> 2)) / 255.0;
    channel[i] = x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
  }
  return 0.2126 * channel[0] + 0.7152 * channel[1] + 0.0722 * channel[2];
}
static double contrast(uint16_t a, uint16_t b) {
  double la = luminance(a), lb = luminance(b);
  return (fmax(la, lb) + 0.05) / (fmin(la, lb) + 0.05);
}
static void clear_recs(void) { nrec = 0; }
static unsigned color_at(unsigned y) {
  unsigned found = 0, color = 0;
  for (unsigned i = 0; i < nrec; ++i) {
    if (recs[i].y != y) continue;
    if (!found) color = recs[i].color;
    else assert(recs[i].color == color);
    found = 1;
  }
  assert(found);
  return color;
}
static void assert_all_colors_at(unsigned y, unsigned expected) {
  assert(color_at(y) == expected);
}
''' + '\n'.join(parts) + r'''

static uint8_t cheat_fixture[4 + 6 * sizeof(t_cheathdr)];
static void setup_cheats(void) {
  *(uint32_t *)cheat_fixture = 6;
  for (unsigned i = 0; i < 6; ++i) {
    t_cheathdr *entry = (t_cheathdr *)(cheat_fixture + 4 + i * sizeof(t_cheathdr));
    entry->slen = 0;
    entry->codelen = 0;
    entry->enabled = i & 1;
  }
  cheat_base_addr = (uintptr_t)cheat_fixture;
}

int main(void) {
  for (unsigned i = 0; i < 512; ++i) msgs[0][i] = "";
  logo_palette_calls = 0;

  /* Palette helper: every production theme and accent fill keeps AA contrast. */
  for (unsigned t = 0; t < 8; ++t) {
    for (unsigned a = 0; a < 7; ++a) {
      uint16_t fill = rgb2gba(a ? accent_rgb[a - 1][1] : theme_rgb[t][4]);
      uint16_t text = selection_text_palette(fill);
      assert(text == 0x0000 || text == 0x7fff);
      double chosen = contrast(text, fill);
      double other = contrast(text == 0x0000 ? 0x7fff : 0x0000, fill);
      assert(chosen >= 4.5);
      assert(chosen >= other);
    }
  }
  assert(selection_text_palette(rgb2gba(0x404040)) == 0x7fff); /* Dark accent */
  assert(selection_text_palette(rgb2gba(0xffffff)) == 0x0000); /* Bright fill */

  /* setup_video_frame publishes the computed selected-row text palette entry. */
  ingame_menu_palette[0] = 0x1111;
  ingame_menu_palette[1] = 0x2222;
  ingame_menu_palette[2] = 0x3333;
  ingame_menu_palette[3] = 0x4444;
  ingame_menu_palette[4] = rgb2gba(0x404040);
  ingame_menu_palette[5] = 1;
  setup_video_frame();
  assert(MEM_PALETTE[FG_COLOR] == ingame_menu_palette[0]);
  assert(MEM_PALETTE[BG_COLOR] == ingame_menu_palette[1]);
  assert(MEM_PALETTE[HI_COLOR] == ingame_menu_palette[2]);
  assert(MEM_PALETTE[SH_COLOR] == ingame_menu_palette[3]);
  assert(MEM_PALETTE[BL_COLOR] == ingame_menu_palette[4]);
  assert(MEM_PALETTE[256 + BL_COLOR] == ingame_menu_palette[4]);
  assert(MEM_PALETTE[SEL_TEXT_COLOR] == 0x7fff);
  assert(MEM_PALETTE[ICON_PAL] == ingame_menu_palette[1]);
  assert(logo_palette_calls == 1);
  ingame_menu_palette[4] = rgb2gba(0xffffff);
  setup_video_frame();
  assert(MEM_PALETTE[SEL_TEXT_COLOR] == 0x0000);

  /* Main menu: enabled and disabled selected rows; popup disables the bar. */
  num_mem_savestates = 2; num_dsk_savestates = 2;
  has_rtc_support = true; savefile_pattern[0] = 'x';
  setup_cheats();
  for (unsigned row = 0; row < 6; ++row) {
    copt = row;
    clear_recs();
    draw_main_menu(frame, 0);
    for (unsigned r = 0; r < 6; ++r)
      assert_all_colors_at(36 + 19 * r, r == row ? SEL_TEXT_COLOR : HI_COLOR);
  }
  savefile_pattern[0] = 0; has_rtc_support = false;
  cheat_base_addr = 0; num_mem_savestates = 0; num_dsk_savestates = 0;
  for (unsigned row = 0; row < 6; ++row) {
    copt = row;
    clear_recs();
    draw_main_menu(frame, 0);
    for (unsigned r = 0; r < 6; ++r) {
      bool enabled = r < 2;
      assert_all_colors_at(36 + 19 * r,
          r == row ? SEL_TEXT_COLOR : (enabled ? HI_COLOR : SH_COLOR));
    }
  }
  popup.msg = "notice";
  for (unsigned row = 0; row < 6; ++row) {
    copt = row;
    clear_recs();
    draw_main_menu(frame, 0);
    for (unsigned r = 0; r < 6; ++r)
      assert_all_colors_at(36 + 19 * r, r < 2 ? HI_COLOR : SH_COLOR);
  }
  popup.msg = 0;

  /* Reset and save menus (including the Go back row). */
  for (unsigned row = 0; row < 4; ++row) {
    copt = row;
    clear_recs();
    draw_reset_menu(frame, 0);
    for (unsigned r = 0; r < 4; ++r)
      assert_all_colors_at(36 + 19 * r, r == row ? SEL_TEXT_COLOR : HI_COLOR);
    clear_recs();
    draw_save_menu(frame, 0);
    for (unsigned r = 0; r < 4; ++r)
      assert_all_colors_at(36 + 19 * r, r == row ? SEL_TEXT_COLOR : HI_COLOR);
  }
  popup.msg = "notice";
  copt = 3;
  clear_recs();
  draw_reset_menu(frame, 0);
  assert_all_colors_at(93, HI_COLOR);
  popup.msg = 0;

  /* RTC menu: only the selected Update row sits on a fill. */
  rtc_date = (t_dec_date){26, 11, 15, 12, 0, 0};
  rtc_speed = 1;
  for (unsigned row = 0; row < 7; ++row) {
    copt = row;
    clear_recs();
    draw_rtc_menu(frame, 0);
    assert(color_at(130) == (row == 6 ? SEL_TEXT_COLOR : HI_COLOR));
  }
  popup.msg = "notice";
  copt = 6;
  clear_recs();
  draw_rtc_menu(frame, 0);
  assert(color_at(130) == HI_COLOR);
  popup.msg = 0;

  /* Savestate menus: memory slots, disabled slots, disk slots and Make persistent. */
  makepers = -1;
  state_slot = 0;
  memslot_valid[0] = 1;
  for (unsigned row = 0; row < 3; ++row) {
    copt = row;
    clear_recs();
    draw_states_menu(frame, 0);
    for (unsigned r = 0; r < 3; ++r)
      assert_all_colors_at(95 + 18 * r, r == row ? SEL_TEXT_COLOR : HI_COLOR);
  }
  memslot_valid[0] = 0;
  for (unsigned row = 0; row < 3; ++row) {
    copt = row;
    clear_recs();
    draw_states_menu(frame, 0);
    for (unsigned r = 0; r < 3; ++r) {
      unsigned expected = r == row ? SEL_TEXT_COLOR : (r == 0 ? HI_COLOR : SH_COLOR);
      assert_all_colors_at(95 + 18 * r, expected);
    }
  }
  popup.msg = "notice";
  copt = 1;
  clear_recs();
  draw_states_menu(frame, 0);
  assert(color_at(95) == HI_COLOR);
  assert(color_at(113) == SH_COLOR);
  assert(color_at(131) == SH_COLOR);
  popup.msg = 0;

  state_slot = -1;
  diskslot_valid[0] = 0;
  for (unsigned row = 0; row < 3; ++row) {
    copt = row;
    clear_recs();
    draw_states_menu(frame, 0);
    for (unsigned r = 0; r < 3; ++r) {
      unsigned expected = r == row ? SEL_TEXT_COLOR : (r == 0 ? HI_COLOR : SH_COLOR);
      assert_all_colors_at(95 + 18 * r, expected);
    }
  }
  makepers = 0;
  for (unsigned row = 0; row < 2; ++row) {
    copt = row;
    clear_recs();
    draw_states_menu(frame, 0);
    assert_all_colors_at(95, row == 0 ? SEL_TEXT_COLOR : HI_COLOR);
    assert_all_colors_at(113, row == 1 ? SEL_TEXT_COLOR : HI_COLOR);
  }
  makepers = -1;
  state_slot = 0;
  memslot_valid[0] = 1;

  /* Cheats menu: checkbox and label on the selected row, including scrolling. */
  setup_cheats();
  for (unsigned row = 0; row < 6; ++row) {
    copt = row;
    clear_recs();
    draw_cheats_menu(frame, 0);
    unsigned soff = row <= 2 ? 0 : 1;
    for (unsigned d = 0; d < 5; ++d) {
      unsigned i = soff + d;
      unsigned y = 40 + 20 * d;
      assert_all_colors_at(y, i == row ? SEL_TEXT_COLOR : HI_COLOR);
    }
  }
  popup.msg = "notice";
  copt = 5;
  clear_recs();
  draw_cheats_menu(frame, 0);
  assert_all_colors_at(120, HI_COLOR);
  popup.msg = 0;

  printf("In-game menu selected text uses black/white contrast on all themes/accents and menus.\n");
  return 0;
}
''')
PY
gcc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -fno-pie -no-pie \
  -I "$root/src" "$tmp/test.c" -o "$tmp/test" -lm
"$tmp/test"
