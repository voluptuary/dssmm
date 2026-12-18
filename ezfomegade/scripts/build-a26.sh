#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=f45d079168f435d12aa496557f11878904d8d3e2
vendor=$(cd -- "$script_dir/../../third_party/a26" && pwd)

if [ ! -f "$vendor/build.sh" ] || [ ! -d "$vendor" ]; then
    echo "Missing vendored A26 source at $vendor" >&2
    exit 2
fi

PLUGIN_NAME=a26
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup A26 "$vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-a26.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

mkdir -p -- "$work/a26"
cp -a -- "$vendor/." "$work/a26/"

plugin_env_setup
( cd -- "$work/a26" && PLUGIN_NAME=a26 bash build.sh )

plugin_cache_store "$work/a26/prototype.elf" "$work/current/a26.gba"
cp "$work/a26/prototype.elf" "${output%.gba}.elf"
mv "$work/current/a26.gba" "$output"
