#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

grep -Fq 'draw_central_text_color("L",frame,16,24,FT_COLOR)' "$root/src/menu.c"
grep -Fq 'draw_central_text_color("R",frame,224,24,FT_COLOR)' "$root/src/menu.c"
grep -Fq 'render_gba_tab_hints(frame)' "$root/src/menu.c"
grep -Fq 'show_game_selection_feedback();' "$root/src/menu.c"
grep -Fq 'progress_action=ProgressGame;' "$root/src/menu.c"
if grep -Fq 'render_loading_ring' "$root/src/menu.c"; then
  echo 'Loading ring must remain reverted.' >&2
  exit 1
fi
grep -Fq 't_dirsave_info dsinfo;' "$root/src/menu.c"
grep -Fq 'progress_action=spop.p.load.l.sram_load_type==SaveLoadSav?' "$root/src/menu.c"
grep -Fq 'fresh_keys=ckeys&~prev_keys;' "$root/src/menu.c"
grep -Fq 'if (!(prev_keys & (1 << i)))' "$root/src/menu.c"

printf 'GBA tab hints, segmented launch ring and fresh-key polling markers passed.\n'
