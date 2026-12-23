#!/usr/bin/env bash
# The pre-popup load feedback has no step count, so it must not paint a
# progress bar or a stuck 0%. Real loads keep the updating percentage.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text()
signature = 'static void render_progress_panel('
start = source.index(signature)
while ';' in source[start:source.index('{', start)]:
    start = source.index(signature, start + len(signature))
end = source.index('\n}', start) + 2
Path(sys.argv[2]).write_text(r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define SCREEN_WIDTH 240
#define TOP_TEXT 247
#define FT_COLOR 18
#define HI_COLOR 19
#define THEME_DSSMM_LIGHT 6
#define THEME_DSSMM_DARK 7
#define MEM_PALETTE ((volatile uint16_t *)0x05000000)
#define LAUNCHER_NAME_BYTES 16
#define MIN(a,b) ((a)<(b)?(a):(b))
#define dup8(x) ((x)|((x)<<8))
#define npf_snprintf snprintf
static unsigned menu_theme = THEME_DSSMM_LIGHT;
static char menu_username[LAUNCHER_NAME_BYTES] = "Test";
static uint32_t launcher_clock_get(void) { return 0; }
static void format_menu_clock(char *out, unsigned n, uint32_t seconds) {
  (void)seconds; snprintf(out, n, "00:00");
}
static unsigned font_width(const char *text) { return (unsigned)strlen(text) * 6; }
static void dssmm_background_palette(volatile uint16_t *palette, bool dark) {
  (void)palette; (void)dark;
}
static void draw_lined_panel(volatile uint8_t *frame) { (void)frame; }
static void render_topbar_styled(volatile uint8_t *frame) { (void)frame; }
static void draw_text_ovf_color(const char *text, volatile uint8_t *frame,
                               unsigned x, unsigned y, unsigned maxw, uint8_t color) {
  (void)text; (void)frame; (void)x; (void)y; (void)maxw; (void)color;
}
static void draw_box_outline(volatile uint8_t *frame, unsigned left, unsigned right,
                             unsigned top, unsigned bottom, uint8_t color) {
  (void)frame; (void)left; (void)right; (void)top; (void)bottom; (void)color;
}
static unsigned fill_halfwords, fill_rows;
static void dma_memset16(volatile void *dst, uint16_t value, uint16_t count) {
  (void)dst; (void)value; fill_halfwords += count; ++fill_rows;
}
enum progress_action {
  ProgressGame, ProgressEmulator, ProgressPrepareEmulator, ProgressSave,
  ProgressPrepareSave, ProgressPatches, ProgressBackup, ProgressRamTest,
  ProgressSdTest, ProgressNor
};
static char captured[8][32];
static unsigned captured_count;
static void progress_text(const char *text, volatile uint8_t *frame,
                          unsigned y, uint8_t color) {
  (void)frame; (void)y; (void)color;
  if (captured_count < 8) snprintf(captured[captured_count++], 32, "%s", text);
}
''' + source[start:end] + r'''
static bool saw_percent(void) {
  for (unsigned i = 0; i < captured_count; ++i)
    if (strchr(captured[i], '%')) return true;
  return false;
}
int main(void) {
  static uint8_t frame[240 * 160];

  captured_count = fill_halfwords = fill_rows = 0;
  render_progress_panel(frame, 0, 0, ProgressGame);
  assert(!saw_percent());
  assert(fill_rows == 0 && fill_halfwords == 0);

  captured_count = fill_halfwords = fill_rows = 0;
  render_progress_panel(frame, 2, 4, ProgressGame);
  assert(saw_percent());
  bool found_label = false, found_50 = false;
  for (unsigned i = 0; i < captured_count; ++i) {
    if (strcmp(captured[i], "Loading game from SD") == 0) found_label = true;
    if (strcmp(captured[i], "50%") == 0) found_50 = true;
  }
  assert(found_label && found_50);
  assert(fill_rows == 16 && fill_halfwords == 50 * 16);

  captured_count = 0;
  render_progress_panel(frame, 1, 1, ProgressGame);
  bool found_100 = false;
  for (unsigned i = 0; i < captured_count; ++i)
    if (strcmp(captured[i], "100%") == 0) found_100 = true;
  assert(found_100);
  return 0;
}
''')
PY
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'Progress panel: busy feedback omits the bar; real loads report 50%%/100%% and fill width.\n'
