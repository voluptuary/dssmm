#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

inc="$repo_root/targets/blue/source"
if [ ! -d "$inc" ]; then
	inc="$repo_root/source"
fi
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$inc" \
	"$repo_root/tests/popup-button-hints-host.c" \
	-o "$test_tmp/popup-button-hints-host"
"$test_tmp/popup-button-hints-host"

source_file="$repo_root/targets/blue/source/ezbluekernel.c"
if [ ! -f "$source_file" ]; then
	source_file="$repo_root/source/ezkernelnew.c"
fi
grep -q 'Launcher_PrepareNorWaitPanel();' "$source_file"
grep -q 'Launcher_DrawNorPopupButtonHints();' "$source_file"
grep -q 'Launcher_RestorePopupMenuRow(row_y, 13);' "$source_file"
grep -q 'launcher_menu_row_y -= 5;' "$source_file"
grep -q 'Launcher_DrawNorPopupPanel(36, 25);//show menu pic' "$source_file"
printf 'BLUE NOR/menu popup chrome and wait panels passed.\n'
