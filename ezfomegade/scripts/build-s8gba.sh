#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
revision=9cc8eee9ab196cb41dbb25196ecd879b0015cceb
vendor=$(cd -- "$script_dir/../../third_party/s8gba" && pwd)

if [ ! -f "$vendor/Makefile" ] || [ ! -d "$vendor/source" ]; then
    echo "Missing vendored S8GBA source at $vendor" >&2
    exit 2
fi

PLUGIN_NAME=s8gba
PLUGIN_REVISIONS=$revision
. "$script_dir/plugin-cache-lib.sh"
plugin_cache_setup S8GBA "$vendor"
plugin_cache_try_hit "$output"

work=$(mktemp -d "${TMPDIR:-/tmp}/dssmm-s8gba.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

# The Makefile derives TARGET from the directory name, so build in a
# subdirectory literally named s8gba.
mkdir -p -- "$work/s8gba"
cp -a -- "$vendor/." "$work/s8gba/"

# The enclosing kernel's recursive make flags do not apply to S8GBA.
plugin_env_setup
env -u MAKEFLAGS -u MFLAGS -u TARGET -u BUILD -u OUTPUT -u SOURCES -u CFILES -u LDFLAGS make -C "$work/s8gba" --no-print-directory

plugin_cache_store "$work/s8gba/s8gba.elf" "$work/s8gba/s8gba.gba"
cp "$work/s8gba/s8gba.elf" "${output%.gba}.elf"
mv "$work/s8gba/s8gba.gba" "$output"
