#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

source_file="$repo_root/source/ezkernelnew.c"
if [ ! -f "$source_file" ]; then
	source_file="$repo_root/targets/blue/source/ezbluekernel.c"
fi
awk '
	/^static u32 Launcher_(IsSystemPath|IsSystemBrowser|BrowserWrapAroundEnabled)\(/ && $0 !~ /;[ \t]*$/ { p=1 }
	p { print }
	p && /^}/ { print ""; p=0; found++ }
	END { if(found != 3) exit 1 }
' "$source_file" > "$test_tmp/wrap-helpers.inc"
[ -s "$test_tmp/wrap-helpers.inc" ] || { echo "FAIL: could not extract wrap scope helpers" >&2; exit 1; }

gcc -std=gnu99 -O2 -Wall -Wextra -Werror \
	-DWRAP_HELPERS_FILE="\"$test_tmp/wrap-helpers.inc\"" \
	"$repo_root/tests/launcher-wrap-system-host.c" \
	-o "$test_tmp/launcher-wrap-system-host"

"$test_tmp/launcher-wrap-system-host"
