#!/bin/sh
# Differentially compare artwork drawing against the original per-pixel row scans.
# Usage: scripts/test-launcher-artwork-draw-host.sh [reference-git-ref [source-file-to-test]]
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
ref=${1:-v8.2.0}
new_src=${2:-$repo_root/source/ezkernelnew.c}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

git -C "$repo_root" show "$ref:source/ezkernelnew.c" > "$tmp/ref.c"

func() { awk -v n="$2" '$0 ~ "^static [^;]* "n"\\(" && $0 !~ /;[ \t]*$/ {p=1} p {print} p && /^}/ {exit}' "$1"; }
build_inc() {
	src=$1; out=$2
	{
		grep -F 'typedef u32 __attribute__((may_alias)) Launcher_PixelPair;' "$src" || true
		func "$src" Launcher_SpanHasTransparent
		func "$src" Launcher_DrawPicClipStride
		func "$src" Launcher_DrawPreparedThumbMasked
	} | sed 's/0x06000000/HOST_VRAM_BASE/g' > "$out"
	grep -q 'Launcher_DrawPicClipStride' "$out" && grep -q 'Launcher_DrawPreparedThumbMasked' "$out" ||
		{ echo "FAIL: could not extract the draw routines from $src" >&2; exit 1; }
}
build_inc "$tmp/ref.c" "$tmp/ref.inc"
build_inc "$new_src" "$tmp/new.inc"

grep -E '^#define LAUNCHER_THUMB_TRANSPARENT_SENTINEL[[:space:]]' "$new_src" > "$tmp/constants.h"
[ "$(wc -l < "$tmp/constants.h")" -eq 1 ] || { echo "FAIL: sentinel constant not found" >&2; exit 1; }

extra=""
grep -q '^static .*Launcher_SpanHasTransparent' "$tmp/new.inc" && extra="-DHAVE_HELPER"
# Compile both implementations with alignment instrumentation, then compare
# every pixel and DMA count in the same process instead of serial checksums.
gcc -std=gnu99 -O2 -Wall -Wno-unused-function -fsanitize=alignment -fno-sanitize-recover=alignment \
    -DSOURCE_CONSTANTS="\"$tmp/constants.h\"" -DFUNCS_FILE="\"$tmp/new.inc\"" \
    -DREFERENCE_FUNCS_FILE="\"$tmp/ref.inc\"" $extra \
    "$repo_root/tests/launcher-artwork-draw-host.c" -o "$tmp/differential"
"$tmp/differential" > "$tmp/results"
cat "$tmp/results"
if grep -q '^span|' "$tmp/results" && ! grep -q '^span|.*mismatches=0$' "$tmp/results"; then
    echo "FAIL: helper disagrees with the exact scan" >&2
    exit 1
fi
