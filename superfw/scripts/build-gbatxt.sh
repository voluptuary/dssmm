#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=75ef05ab438abea66e63bb92d85a47aba8314b9a
vendor=$(cd -- "$script_dir/../../third_party/gbatxt" && pwd)
gbavid_vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$gbavid_vendor/gbaSD" ]; then
    echo "Missing vendored GBAtxt source at $vendor / $gbavid_vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored sources and revision
# match. The key covers every build input (the gbatxt tree plus the gbaSD
# tree its Makefile reaches via ../gbavid/gbaSD), so a source change
# always produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum;
    cd -- "$gbavid_vendor/gbaSD" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_GBATXT_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/gbatxt}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_GBATXT_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/txt.gba" ] && [ -f "$cache_dir/txt.elf" ]; then
        cp -- "$cache_dir/txt.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/txt.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbatxt.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The plugin Makefile expects ../gbavid/gbaSD relative to gbatxt/, so
# stage the two vendored trees as siblings in the scratch directory.
mkdir -p -- "$work/gbatxt" "$work/gbavid"
cp -a -- "$vendor/." "$work/gbatxt/"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"

# SuperFW builds the upstream flags unmodified (byte-identical to
# the EZ lanes and the upstream release).

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$PATH"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbatxt" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/gbatxt/txt.elf" "$cache_dir/txt.elf.tmp"
    cp -- "$work/gbatxt/txt.gba" "$cache_dir/txt.gba.tmp"
    mv -- "$cache_dir/txt.elf.tmp" "$cache_dir/txt.elf"
    mv -- "$cache_dir/txt.gba.tmp" "$cache_dir/txt.gba"
fi
cp "$work/gbatxt/txt.elf" "${output%.gba}.elf"
mv "$work/gbatxt/txt.gba" "$output"
