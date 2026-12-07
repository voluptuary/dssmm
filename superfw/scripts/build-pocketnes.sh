#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=9c07f3d1d2a26b957769c5cde942060cc9ea6e64
vendor=$(cd -- "$script_dir/../../third_party/pocketnes" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/src" ]; then
    echo "Missing vendored PocketNES source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source and revision
# match. The key covers every build input, so a source change always
# produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_POCKETNES_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/pocketnes}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_POCKETNES_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/pocketnes.gba" ] && [ -f "$cache_dir/pocketnes.elf" ]; then
        cp -- "$cache_dir/pocketnes.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/pocketnes.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "$(dirname "$output")/pocketnes.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

cp -a -- "$vendor/." "$work/"
# The enclosing kernel's recursive make flags do not apply to PocketNES.
env -u MAKEFLAGS -u MFLAGS make -C "$work" --no-print-directory \
    LIBGBA="${LIBGBA:-$DEVKITPRO/libgba}"

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/pocketnes.elf" "$cache_dir/pocketnes.elf.tmp"
    cp -- "$work/pocketnes.gba" "$cache_dir/pocketnes.gba.tmp"
    mv -- "$cache_dir/pocketnes.elf.tmp" "$cache_dir/pocketnes.elf"
    mv -- "$cache_dir/pocketnes.gba.tmp" "$cache_dir/pocketnes.gba"
fi
cp "$work/pocketnes.elf" "${output%.gba}.elf"
mv "$work/pocketnes.gba" "$output"
