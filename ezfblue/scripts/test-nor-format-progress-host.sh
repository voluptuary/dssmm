#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

source_file="$repo_root/targets/blue/source/ezbluekernel.c"
adapter="$repo_root/targets/blue/source/blue_frontend_adapter.c"

grep -q 'Launcher_PrepareNorWaitPanel();' "$adapter"
grep -q 'DrawHZText12(gl_formatnor_info2, message_length, message_x, 82' "$adapter"
grep -q 'Blue_DrawNorProgress(0, NOR_FAT_SIZE);' "$adapter"
grep -q 'Blue_DrawNorProgress((address - First_game_address) / 0x20000 + 1, NOR_FAT_SIZE);' "$adapter"
grep -q 'Launcher_PrepareNorWaitPanel();' "$source_file"
grep -q 'Blue_DrawNorProgress(0, blocks);' "$source_file"
grep -q 'Deleting...' "$source_file"
grep -q 'Launcher_DrawNorPopupButtonHints();' "$source_file"

printf 'BLUE NOR format/delete progress and wait-panel wiring passed.\n'
