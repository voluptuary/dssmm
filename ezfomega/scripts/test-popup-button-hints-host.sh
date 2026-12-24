#!/bin/sh
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

gcc -std=c99 -O2 -Wall -Wextra -Werror \
	"$repo_root/tests/popup-button-hints-host.c" \
	-o "$test_tmp/popup-button-hints-host"
"$test_tmp/popup-button-hints-host"

grep -q 'Launcher_PrepareNorWaitPanel();' "$repo_root/source/ezkernelnew.c"
grep -q 'Launcher_DrawNorPopupButtonHints();' "$repo_root/source/ezkernelnew.c"
grep -q 'Launcher_RestorePopupMenuRow(row_y, 13);' "$repo_root/source/ezkernelnew.c"
grep -q 'launcher_menu_row_y -= 5;' "$repo_root/source/ezkernelnew.c"
grep -q 'Launcher_DrawNorPopupPanel(36, 25);//show menu pic' "$repo_root/source/ezkernelnew.c"
grep -q 'Launcher_PrepareNorWaitPanel();' "$repo_root/source/NORflash_OP.c"
grep -q 'DrawHZText12(gl_formatnor_info2, message_length, message_x, 82' "$repo_root/source/NORflash_OP.c"
grep -q 'NOR_DrawProgress(0);' "$repo_root/source/NORflash_OP.c"
printf 'OMEGA NOR/menu popup chrome and wait panels passed.\n'
