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

plugin_cache_store "$work/a26/prototype.elf" "$work/candidate/a26.gba"
cp "$work/a26/prototype.elf" "${output%.gba}.elf"
mv "$work/candidate/a26.gba" "$output"
