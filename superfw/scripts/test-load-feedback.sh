#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

grep -Fq 'uint8_t arrow_color=menu_theme>=THEME_DSSMM_LIGHT?FT_COLOR:BG_COLOR;' "$root/src/menu.c"
grep -Fq 'uint8_t letter_color=menu_theme>=THEME_DSSMM_LIGHT?BG_COLOR:FT_COLOR;' "$root/src/menu.c"
grep -Fq 'static const uint8_t arrow_widths[]={4,8,12,16,18,20,20,18,16,12,8,4};' "$root/src/menu.c"
grep -Fq 'draw_tab_letter(frame,19,letter_color,false);' "$root/src/menu.c"
grep -Fq 'draw_tab_letter(frame,221,letter_color,true);' "$root/src/menu.c"
grep -Fq 'draw_central_text_ovf(msgs[lang_id][MSG_GBALOAD_MINFO],frame,120,23,192)' "$root/src/menu.c"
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

printf 'GBA tab hints, A-key feedback and fresh-key polling markers passed.\n'
