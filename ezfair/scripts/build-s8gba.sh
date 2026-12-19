#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=9cc8eee9ab196cb41dbb25196ecd879b0015cceb
vendor=$(cd -- "$script_dir/../../third_party/s8gba" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/source" ]; then
    echo "Missing vendored S8GBA source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source and revision
# match. The key covers every build input, so a source change always
# produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_S8GBA_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/s8gba}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_S8GBA_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/s8gba.gba" ] && [ -f "$cache_dir/s8gba.elf" ]; then
        cp -- "$cache_dir/s8gba.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/s8gba.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-s8gba.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The Makefile derives TARGET from the directory name, so build in a
# subdirectory literally named s8gba.
mkdir -p -- "$work/s8gba"
cp -a -- "$vendor/." "$work/s8gba/"

# The enclosing kernel's recursive make flags do not apply to S8GBA.
export DEVKITARM="${DEVKITARM:-${DEVKITPRO:-/opt/devkitpro}/devkitARM}"
export LIBGBA="${LIBGBA:-${DEVKITPRO:-/opt/devkitpro}/libgba}"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/s8gba" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/s8gba/s8gba.elf" "$cache_dir/s8gba.elf.tmp"
    cp -- "$work/s8gba/s8gba.gba" "$cache_dir/s8gba.gba.tmp"
    mv -- "$cache_dir/s8gba.elf.tmp" "$cache_dir/s8gba.elf"
    mv -- "$cache_dir/s8gba.gba.tmp" "$cache_dir/s8gba.gba"
fi
cp "$work/s8gba/s8gba.elf" "${output%.gba}.elf"
mv "$work/s8gba/s8gba.gba" "$output"
