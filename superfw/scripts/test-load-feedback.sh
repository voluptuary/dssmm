#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

grep -Fq 'draw_central_text_color("L",frame,16,23,BG_COLOR)' "$root/src/menu.c"
grep -Fq 'draw_central_text_color("R",frame,224,23,BG_COLOR)' "$root/src/menu.c"
grep -Fq 'render_loading_ring(frame,120,68,16,10)' "$root/src/menu.c"
grep -Fq 'if(done==0 && total<=1)progress_ring_phase=0;' "$root/src/menu.c"
grep -Fq 't_dirsave_info dsinfo;' "$root/src/menu.c"
grep -Fq 'progress_action=spop.p.load.l.sram_load_type==SaveLoadSav?' "$root/src/menu.c"
grep -Fq 'fresh_keys=ckeys&~prev_keys;' "$root/src/menu.c"
grep -Fq 'if (!(prev_keys & (1 << i)))' "$root/src/menu.c"

printf 'GBA tab hints, segmented launch ring and fresh-key polling markers passed.\n'
