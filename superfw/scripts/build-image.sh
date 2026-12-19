#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
# Pinned upstream commits: image viewer (voluptuary/pogo.gba image/) and
# the gbaSD tree it builds against (voluptuary/pogo.gba gbavid/gbaSD,
# vendored as third_party/gbavid). See third_party/image/UPSTREAM.md.
revision=26e45aa5e39bc6bf73601cf0d869281ffd96d86c
gbasd_revision=fa992b33ad54a2f1fcd58f56f75772a669b8c4d5
vendor=$(cd -- "$script_dir/../../third_party/image" && pwd)
gbavid_vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/plugin/Makefile" ] || [ ! -d "$gbavid_vendor/gbaSD" ]; then
    echo "Missing vendored image viewer source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored sources and revisions
# match. The key covers every build input (the image tree plus the gbaSD
# tree the plugin Makefile reaches via ../../gbavid/gbaSD), so a source
# change always produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum;
    cd -- "$gbavid_vendor/gbaSD" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_IMAGE_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/image}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n%s\n' \
    "$revision" "$gbasd_revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_IMAGE_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/image.gba" ] && [ -f "$cache_dir/image.elf" ]; then
        cp -- "$cache_dir/image.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/image.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-image.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The plugin Makefile expects ../../gbavid/gbaSD relative to plugin/, so
# stage the two vendored trees as siblings in the scratch directory.
mkdir -p -- "$work/image" "$work/gbavid"
cp -a -- "$vendor/." "$work/image/"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$PATH"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/image/plugin" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/image/plugin/image.elf" "$cache_dir/image.elf.tmp"
    cp -- "$work/image/plugin/image.gba" "$cache_dir/image.gba.tmp"
    mv -- "$cache_dir/image.elf.tmp" "$cache_dir/image.elf"
    mv -- "$cache_dir/image.gba.tmp" "$cache_dir/image.gba"
fi
cp "$work/image/plugin/image.elf" "${output%.gba}.elf"
mv "$work/image/plugin/image.gba" "$output"
