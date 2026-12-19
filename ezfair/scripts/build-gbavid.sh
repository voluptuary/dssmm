#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=b3a1c086ef5aa84865db62a21bf09e54c50ce782
vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/plugin/Makefile" ] || [ ! -d "$vendor/gbaSD" ]; then
    echo "Missing vendored GBAvid source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source and revision
# match. The key covers every build input, so a source change always
# produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_GBAVID_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/gbavid}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_GBAVID_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/agv.gba" ] && [ -f "$cache_dir/agv.elf" ]; then
        cp -- "$cache_dir/agv.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/agv.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbavid.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p -- "$work/gbavid"
cp -a -- "$vendor/." "$work/gbavid/"

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$PATH"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbavid/plugin" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/gbavid/plugin/agv.elf" "$cache_dir/agv.elf.tmp"
    cp -- "$work/gbavid/plugin/agv.gba" "$cache_dir/agv.gba.tmp"
    mv -- "$cache_dir/agv.elf.tmp" "$cache_dir/agv.elf"
    mv -- "$cache_dir/agv.gba.tmp" "$cache_dir/agv.gba"
fi
cp "$work/gbavid/plugin/agv.elf" "${output%.gba}.elf"
mv "$work/gbavid/plugin/agv.gba" "$output"
