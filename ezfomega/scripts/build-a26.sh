#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=d0bbdaf4ba5924dcfc168bfb940e2b13375bf433
vendor=$(cd -- "$script_dir/../../third_party/a26" && pwd)

if [ ! -f "$vendor/build.sh" ] || [ ! -d "$vendor" ]; then
    echo "Missing vendored A26 source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source and revision
# match. The key covers every build input, so a source change always
# produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_A26_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/a26}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n' \
    "$revision" "$vendor_hash"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_A26_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/a26.gba" ] && [ -f "$cache_dir/a26.elf" ]; then
        cp -- "$cache_dir/a26.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/a26.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-a26.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p -- "$work/a26"
cp -a -- "$vendor/." "$work/a26/"

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$PATH"
( cd -- "$work/a26" && PLUGIN_NAME=a26 bash build.sh )

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/a26/prototype.elf" "$cache_dir/a26.elf.tmp"
    cp -- "$work/candidate/a26.gba" "$cache_dir/a26.gba.tmp"
    mv -- "$cache_dir/a26.elf.tmp" "$cache_dir/a26.elf"
    mv -- "$cache_dir/a26.gba.tmp" "$cache_dir/a26.gba"
fi
cp "$work/a26/prototype.elf" "${output%.gba}.elf"
mv "$work/candidate/a26.gba" "$output"
