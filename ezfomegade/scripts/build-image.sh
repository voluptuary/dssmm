#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
# Pinned upstream commits: image viewer (voluptuary/pogo.gba image/) and
# the gbaSD tree it builds against (voluptuary/pogo.gba gbavid/gbaSD,
# vendored as third_party/gbavid). See third_party/image/UPSTREAM.md.
revision=26e45aa5e39bc6bf73601cf0d869281ffd96d86c
gbasd_revision=5d371d9d6888fe79c22f0c41625db53098604dba
vendor=$(cd -- "$script_dir/../../third_party/image" && pwd)
gbavid_vendor=$(cd -- "$script_dir/../../third_party/gbavid" && pwd)

if [ ! -f "$vendor/plugin/Makefile" ] || [ ! -d "$gbavid_vendor/gbaSD" ]; then
    echo "Missing vendored image viewer source at $vendor" >&2
    exit 2
fi

PLUGIN_NAME=image
PLUGIN_REVISIONS=$revision
PLUGIN_KEY_EXTRA=$gbasd_revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup IMAGE "$vendor" "$gbavid_vendor/gbaSD"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-image.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The plugin Makefile expects ../../gbavid/gbaSD relative to plugin/, so
# stage the two vendored trees as siblings in the scratch directory.
mkdir -p -- "$work/image" "$work/gbavid"
cp -a -- "$vendor/." "$work/image/"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"

plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/image/plugin" --no-print-directory

plugin_cache_store "$work/image/plugin/image.elf" "$work/image/plugin/image.gba"
cp "$work/image/plugin/image.elf" "${output%.gba}.elf"
mv "$work/image/plugin/image.gba" "$output"
