#!/usr/bin/env bash
set -euo pipefail

variant=$1
output=$(realpath -m "$2")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=d361a2ed10c9246cdb11cf8f3ea36efbd091cdf2
vendor=$(cd -- "$script_dir/../../third_party/satoru" && pwd)
name="satoru${variant:+_$variant}"

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/src" ]; then
    echo "Missing vendored Satoru source at $vendor" >&2
    exit 2
fi

PLUGIN_NAME=$name
PLUGIN_CACHE_SUBDIR=satoru
PLUGIN_REVISIONS=$revision
PLUGIN_KEY_EXTRA=$variant
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup SATORU "$vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "$(dirname "$output")/satoru.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

cp -a -- "$vendor/." "$work/"

# The enclosing kernel's recursive make flags do not apply to Satoru.
plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work" --no-print-directory \
    VARIANT="$variant" LIBGBA="${LIBGBA:-$DEVKITPRO/libgba}"

plugin_cache_store "$work/$name.elf" "$work/$name.gba"
cp "$work/$name.elf" "${output%.gba}.elf"
mv "$work/$name.gba" "$output"
