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

PLUGIN_NAME=agv
PLUGIN_CACHE_SUBDIR=gbavid
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup GBAVID "$vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbavid.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p -- "$work/gbavid"
cp -a -- "$vendor/." "$work/gbavid/"

plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbavid/plugin" --no-print-directory

plugin_cache_store "$work/gbavid/plugin/agv.elf" "$work/gbavid/plugin/agv.gba"
cp "$work/gbavid/plugin/agv.elf" "${output%.gba}.elf"
mv "$work/gbavid/plugin/agv.gba" "$output"
