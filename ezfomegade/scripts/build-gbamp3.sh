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

PLUGIN_NAME=mp3
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup GBAMP3 "$vendor" "$gbavid_vendor/gbaSD"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-gbamp3.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The plugin Makefile expects ../gbavid/gbaSD relative to gbamp3/, so
# stage the two vendored trees as siblings in the scratch directory.
mkdir -p -- "$work/gbamp3" "$work/gbavid"
cp -a -- "$vendor/." "$work/gbamp3/"
cp -a -- "$gbavid_vendor/." "$work/gbavid/"

plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/gbamp3" --no-print-directory

plugin_cache_store "$work/gbamp3/mp3.elf" "$work/gbamp3/mp3.gba"
cp "$work/gbamp3/mp3.elf" "${output%.gba}.elf"
mv "$work/gbamp3/mp3.gba" "$output"
