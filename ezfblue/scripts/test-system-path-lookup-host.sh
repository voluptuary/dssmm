#!/bin/sh
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
source_file="$repo_root/targets/blue/source/ezbluekernel.c"

grep -q 'static u32 Launcher_IsSystemPath(const char \*path)' "$source_file"
grep -q 'if(Launcher_IsSystemPath(rom_dir))' "$source_file"
grep -q 'if(Launcher_IsSystemPath(fullpath) !=' "$source_file"
grep -q 'Launcher_IsSystemPath(Launcher_FavouritesBuffer()\[index\]))' "$source_file"

printf 'BLUE /SYSTEM path and favourite-namespace guards present.\n'
