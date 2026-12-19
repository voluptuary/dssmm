#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=e80820e52603ef6a67a3dc298b413004d72261d9
vendor=$(cd -- "$script_dir/../../third_party/ngpgba" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/source" ]; then
    echo "Missing vendored NGPGBA source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source and revision
# match. The key covers every build input, so a source change always
# produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_NGPGBA_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/ngpgba}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_NGPGBA_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/ngpgba.gba" ] && [ -f "$cache_dir/ngpgba.elf" ]; then
        cp -- "$cache_dir/ngpgba.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/ngpgba.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-ngpgba.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The Makefile derives TARGET from the directory name, so build in a
# subdirectory literally named ngpgba.
mkdir -p -- "$work/ngpgba"
cp -a -- "$vendor/." "$work/ngpgba/"

# The enclosing kernel's recursive make flags do not apply to NGPGBA.
export DEVKITARM="${DEVKITARM:-${DEVKITPRO:-/opt/devkitpro}/devkitARM}"
export LIBGBA="${LIBGBA:-${DEVKITPRO:-/opt/devkitpro}/libgba}"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/ngpgba" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/ngpgba/ngpgba.elf" "$cache_dir/ngpgba.elf.tmp"
    cp -- "$work/ngpgba/ngpgba.gba" "$cache_dir/ngpgba.gba.tmp"
    mv -- "$cache_dir/ngpgba.elf.tmp" "$cache_dir/ngpgba.elf"
    mv -- "$cache_dir/ngpgba.gba.tmp" "$cache_dir/ngpgba.gba"
fi
cp "$work/ngpgba/ngpgba.elf" "${output%.gba}.elf"
mv "$work/ngpgba/ngpgba.gba" "$output"
