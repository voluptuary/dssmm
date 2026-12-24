#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

source_file="$repo_root/source/ezkernelnew.c"

awk '
	/^static u32 Launcher_IsSystemPath\(/ && $0 !~ /;[ \t]*$/ { p=1 }
	p { print }
	p && /^}/ { print ""; exit }
' "$source_file" > "$test_tmp/is-system-path.inc"
[ -s "$test_tmp/is-system-path.inc" ] || { echo "FAIL: could not extract Launcher_IsSystemPath" >&2; exit 1; }

cat > "$test_tmp/test.c" <<'C'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
typedef unsigned int u32;
#include "is-system-path.inc"
static void expect(int c,const char*m){ if(!c){fprintf(stderr,"FAIL: %s\n",m); exit(1);} }
int main(void){
	expect(Launcher_IsSystemPath("/SYSTEM"), "root");
	expect(Launcher_IsSystemPath("/SYSTEM/KERNELS"), "subdir");
	expect(Launcher_IsSystemPath("/system/KERNELS"), "case");
	expect(!Launcher_IsSystemPath("/SYSTEMX"), "sibling");
	expect(!Launcher_IsSystemPath("/"), "root path");
	puts("AIR /SYSTEM path policy passed.");
	return 0;
}
C
gcc -std=gnu99 -O2 -Wall -Wextra -Werror "$test_tmp/test.c" -o "$test_tmp/test"
"$test_tmp/test"
