#!/bin/sh
# Extracts the production Check_game_RTS_FAT() from the AIR kernel and runs it
# against a mocked FatFs chain, proving the shared FPGA FAT/parameter table is
# bounds-checked (a fragmented ROM chain must never overwrite the parameter
# area or EWRAM past the table).
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

awk '/^u32 Check_game_RTS_FAT\(/{p=1} p{print} p&&/^}\r?$/{exit}' \
	"$repo_root/source/ezkernelnew.c" > "$test_tmp/check-game-rts-fat.impl.c"
[ -s "$test_tmp/check-game-rts-fat.impl.c" ] || {
	echo "FAIL: could not extract Check_game_RTS_FAT()" >&2
	exit 1
}

fat_table_size=$(awk '$1 == "#define" && $2 == "FAT_table_size" {print $3}' "$repo_root/source/ez_define.h")
fat_table_rts_offset=$(awk '$1 == "#define" && $2 == "FAT_table_RTS_offset" {print $3}' "$repo_root/source/ez_define.h")
[ -n "$fat_table_size" ] && [ -n "$fat_table_rts_offset" ] || {
	echo "FAIL: could not read FAT table constants from ez_define.h" >&2
	exit 1
}

gcc -std=c11 -O2 -Wall -Wextra -Werror \
	-I"$repo_root/source" \
	-DEXPECTED_FAT_TABLE_SIZE="$fat_table_size" \
	-DEXPECTED_FAT_TABLE_RTS_OFFSET="$fat_table_rts_offset" \
	-DCHECK_GAME_RTS_FAT_IMPL="\"$test_tmp/check-game-rts-fat.impl.c\"" \
	"$repo_root/tests/fat-table-builder-host.c" \
	-o "$test_tmp/fat-table-builder-host"

"$test_tmp/fat-table-builder-host"
