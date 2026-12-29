#!/usr/bin/env bash
set -euo pipefail

variant=$1
output=$(realpath -m "$2")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=ffa4229b1830ebb51ed05656050c4701a56d7b89
source=satoru
case "${3:-}" in
    legacy)
        revision=57a07b399585683d36df6b9dbb074b6976aafb4d
        source=satoru-v1.20
        ;;
    '') ;;
    *) echo "Unknown Satoru build selection: $3" >&2; exit 2 ;;
esac
vendor=$(cd -- "$script_dir/../../third_party/$source" && pwd)
name="satoru${variant:+_$variant}"

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/src" ]; then
    echo "Missing vendored Satoru source at $vendor" >&2
    exit 2
fi

# Reuse an identical build when the script, vendored source, revision
# and variant match. The key covers every build input, so a source or patch
# change always produces a fresh build.
vendor_hash=$( { cd -- "$vendor" && find . -type f -print0 | sort -z |
    xargs -0 sha256sum; } | sha256sum | cut -d' ' -f1 )
cache_root=${DSSMM_SATORU_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/dssmm/satoru}
cache_key=$( { cat -- "$0"; printf '%s\n%s\n%s\n' \
    "$revision" "$vendor_hash" "$variant"; } | sha256sum | cut -d' ' -f1 )
cache_dir=$cache_root/$cache_key
use_cache=1
[ -n "${DSSMM_SATORU_NO_CACHE:-}" ] && use_cache=0
if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_root"
    if command -v flock >/dev/null 2>&1; then
        exec 9>"$cache_root/$cache_key.lock"
        flock 9
    fi
    if [ -f "$cache_dir/$name.gba" ] && [ -f "$cache_dir/$name.elf" ]; then
        cp -- "$cache_dir/$name.elf" "${output%.gba}.elf"
        cp -- "$cache_dir/$name.gba" "$output"
        exit 0
    fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-satoru.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

cp -a -- "$vendor/." "$work/"

# The enclosing kernel's recursive make flags do not apply to Satoru.
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work" --no-print-directory \
    VARIANT="$variant" LIBGBA="${LIBGBA:-$DEVKITPRO/libgba}"

if [ "$use_cache" = 1 ]; then
    mkdir -p -- "$cache_dir"
    cp -- "$work/$name.elf" "$cache_dir/$name.elf.tmp"
    cp -- "$work/$name.gba" "$cache_dir/$name.gba.tmp"
    mv -- "$cache_dir/$name.elf.tmp" "$cache_dir/$name.elf"
    mv -- "$cache_dir/$name.gba.tmp" "$cache_dir/$name.gba"
fi
cp "$work/$name.elf" "${output%.gba}.elf"
mv "$work/$name.gba" "$output"
