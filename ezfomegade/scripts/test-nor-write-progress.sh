#!/usr/bin/env bash
# The NOR write bar must stay inside its 96px frame and must never paint
# text or restore panel rows over the game artwork above it.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/source/NORflash_OP.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import re, sys
source = Path(sys.argv[1]).read_text()
def function(signature):
    start = source.index(signature)
    end = source.index('\n}', start) + 2
    return source[start:end]
defines = '\n'.join(line for line in source.splitlines()
                    if re.match(r'#define NOR_PROGRESS_[XYWH]\b', line))
Path(sys.argv[2]).write_text(r'''
#include <assert.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint16_t u16;
''' + defines + r'''
static u16 gl_color_selectBG_sd = 1, gl_color_text = 2;
static unsigned clears, bad_bounds;
static u32 clear_x, clear_y, clear_w, clear_h, clear_color;
static void Clear(u32 x, u32 y, u32 w, u32 h, u16 color, int direct) {
  (void)direct;
  if (x != NOR_PROGRESS_X || y != NOR_PROGRESS_Y || w > NOR_PROGRESS_W ||
      h != NOR_PROGRESS_H) bad_bounds++;
  clear_x = x; clear_y = y; clear_w = w; clear_h = h; clear_color = color;
  clears++;
}
static void Launcher_UpdateNORWriteClock(u32 force) { (void)force; }
''' + function('static void NOR_DrawWriteProgress(') + r'''
int main(void) {
  u32 last = 101;
  /* No block count: draw nothing, never divide by zero. */
  NOR_DrawWriteProgress(0, 0, &last);
  NOR_DrawWriteProgress(1, 0, &last);
  assert(clears == 0);
  /* Background clear plus a proportional fill. */
  last = 101;
  NOR_DrawWriteProgress(0, 4, &last);
  assert(clears == 1 && clear_w == NOR_PROGRESS_W && clear_color == gl_color_selectBG_sd);
  NOR_DrawWriteProgress(2, 4, &last);
  assert(clears == 3 && clear_w == NOR_PROGRESS_W / 2 && clear_color == gl_color_text);
  /* Same percentage: no repaint. */
  NOR_DrawWriteProgress(2, 4, &last);
  assert(clears == 3);
  NOR_DrawWriteProgress(4, 4, &last);
  assert(clears == 5 && clear_w == NOR_PROGRESS_W);
  assert(bad_bounds == 0);
  return 0;
}
''')
PY
gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'NOR write bar stays bounded, skips zero totals and leaves the artwork rows untouched.\n'
