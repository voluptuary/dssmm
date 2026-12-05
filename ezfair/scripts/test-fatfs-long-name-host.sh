#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

cp -R "$repo_root/source/ff16" "$test_tmp/ff16"
sed -i 's/#define FF_USE_MKFS[[:space:]]*0/#define FF_USE_MKFS 1/' "$test_tmp/ff16/ffconf.h"

gcc -std=c99 -O2 -Wall -Wextra \
	-I"$test_tmp/ff16" -I"$repo_root/source" \
	"$test_tmp/ff16/ff.c" "$test_tmp/ff16/ffunicode.c" \
	"$repo_root/tests/fatfs-long-name-host.c" "$repo_root/source/air_settings.c" \
	-Wl,--wrap=f_rename \
	-o "$test_tmp/fatfs-long-name-host"

"$test_tmp/fatfs-long-name-host"
