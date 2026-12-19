#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
# Pinned upstream commit: pogo.gba `baf0aa3` (GBAmp3 v1.0.10).
# The SD/FatFs layer is the vendored gbavid gbaSD tree (see
# third_party/gbamp3/UPSTREAM.md).
revision=baf0aa3e95e435c1c92f7012bd7f3791c4f03417
vendor=$(cd -- "$script_dir/../../third_party/gbamp3" && pwd)
gbavid_vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$gbavid_vendor/gbaSD" ]; then
    echo "Missing vendored GBAmp3 source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored sources and revision
# match. The key covers every build input (the gbamp3 tree plus the gbaSD
# tree its Makefile reaches via ../gbavid/gbaSD), so a source change
# always produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum;
    cd -- "$gbavid_vendor/gbaSD" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_GBAMP3_CACHE:-${XDG_CACHE_HOME:-${HOME:-/tmp}/.cache}/dssmm/gbamp3}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_GBAMP3_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/mp3.gba" ] && [ -f "$cache_dir/mp3.elf" ]; then
        cp -- "$cache_dir/mp3.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/mp3.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbamp3.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The plugin Makefile expects ../gbavid/gbaSD relative to gbamp3/, so
# stage the two vendored trees as siblings in the scratch directory.
mkdir -p -- "$work/gbamp3" "$work/gbavid"
cp -a -- "$vendor/." "$work/gbamp3/"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"

# SuperFW builds the upstream flags unmodified (byte-identical to
# the EZ lanes and the upstream release): the MP3G chunk lives in
# the pre-directsave slack on Chis, so no -Os shrink is needed.
# (An earlier -Os-glue hybrid measured ~6 points higher CPU on the
# plugin's own decode-load meter and was reverted 2026-12-12.)

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$PATH"
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbamp3" --no-print-directory

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/gbamp3/mp3.elf" "$cache_dir/mp3.elf.tmp"
    cp -- "$work/gbamp3/mp3.gba" "$cache_dir/mp3.gba.tmp"
    mv -- "$cache_dir/mp3.elf.tmp" "$cache_dir/mp3.elf"
    mv -- "$cache_dir/mp3.gba.tmp" "$cache_dir/mp3.gba"
fi
cp "$work/gbamp3/mp3.elf" "${output%.gba}.elf"
mv "$work/gbamp3/mp3.gba" "$output"
