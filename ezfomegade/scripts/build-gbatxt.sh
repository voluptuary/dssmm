#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=75ef05ab438abea66e63bb92d85a47aba8314b9a
vendor=$(cd -- "$script_dir/../../third_party/gbatxt" && pwd)
gbavid_vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$gbavid_vendor/gbaSD" ]; then
    echo "Missing vendored GBAtxt/GBAvid source at $vendor / $gbavid_vendor" >&2
    exit 2
fi

# GBAtxt builds against the shared gbaSD tree in the vendored GBAvid
# tree (upstream ../gbavid/gbaSD layout), so both trees are staged as
# siblings in the work directory.
PLUGIN_NAME=txt
PLUGIN_CACHE_SUBDIR=gbatxt
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup GBATXT "$vendor" "$gbavid_vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbatxt.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p -- "$work/gbavid" "$work/gbatxt"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"
cp -a -- "$vendor/." "$work/gbatxt/"

plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbatxt" --no-print-directory

plugin_cache_store "$work/gbatxt/txt.elf" "$work/gbatxt/txt.gba"
cp "$work/gbatxt/txt.elf" "${output%.gba}.elf"
mv "$work/gbatxt/txt.gba" "$output"
