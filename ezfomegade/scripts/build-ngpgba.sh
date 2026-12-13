#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=feed8c7b3073663f631d24bec18a0f1dc9b6e8fb
vendor=$(cd -- "$script_dir/../../third_party/ngpgba" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/source" ]; then
    echo "Missing vendored NGPGBA source at $vendor" >&2
    exit 2
fi

PLUGIN_NAME=ngpgba
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup NGPGBA "$vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-ngpgba.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The Makefile derives TARGET from the directory name, so build in a
# subdirectory literally named ngpgba.
mkdir -p -- "$work/ngpgba"
cp -a -- "$vendor/." "$work/ngpgba/"

# The enclosing kernel's recursive make flags do not apply to NGPGBA.
plugin_env_setup
env -u MAKEFLAGS -u MFLAGS make -C "$work/ngpgba" --no-print-directory

plugin_cache_store "$work/ngpgba/ngpgba.elf" "$work/ngpgba/ngpgba.gba"
cp "$work/ngpgba/ngpgba.elf" "${output%.gba}.elf"
mv "$work/ngpgba/ngpgba.gba" "$output"
