#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

extract_function()
{
	source_file=$1
	function_name=$2
	awk -v name="$function_name" \
		'$0 ~ ("^static [^;]*[ *]" name "\\(") && $0 !~ /;[ \t]*$/ { printing = 1 }
		printing { print }
		printing && /^}/ { exit }' "$source_file"
}

{
	grep '^#define NOR_PROGRESS_STEPS ' "$repo_root/source/NORflash_OP.c"
	grep '^#define NOR_VERIFY_PROGRESS_INTERVAL ' "$repo_root/source/NORflash_OP.c"
	extract_function "$repo_root/source/NORflash_OP.c" NOR_ProgressStepCount
	extract_function "$repo_root/source/NORflash_OP.c" NOR_ShouldReportEraseProgress
	awk '/^u8 FormatNor\(\)/ { printing = 1 }
		printing { print }
		printing && /^}/ { exit }' "$repo_root/source/NORflash_OP.c"
} > "$test_tmp/nor-format.impl.h"

gcc -std=c99 -O2 -Wall -Wextra -Werror \
	-I"$test_tmp" -I"$repo_root/source" \
	"$repo_root/tests/nor-format-host.c" \
	-o "$test_tmp/nor-format-host"
"$test_tmp/nor-format-host"

awk '
	/^u8 NOR_list_MENU\(/ { in_menu = 1 }
	in_menu && /u8 format_result = FormatNor\(\)/ { in_format = 1 }
	in_format && /if\(format_result == 0\)/ { in_cancel = 1 }
	in_cancel && /re_menu = 1;/ { redraw_menu = 1 }
	in_cancel && /continue;/ { return_to_menu = 1; exit }
	END { if(!(redraw_menu && return_to_menu)) exit 1 }
' "$repo_root/source/ezkernelnew.c"

grep -q 'NOR_ShouldReportEraseProgress(byte_offset)' \
	"$repo_root/source/NORflash_OP.c"
printf 'NOR format progress, wait panel, cancellation and catalog wiring passed.\n'
