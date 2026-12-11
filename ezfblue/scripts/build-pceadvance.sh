#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
vendor=$(cd -- "$script_dir/../../third_party/pceadvance" && pwd)
expected_sha256=a4aa5f4efa69bef246537414be9799eb5f2c4f4f90f8439ea0cc17d4de179740

# Binary-only vendoring for now: no reproducible source build exists
# in the devcontainer yet (upstream needs the original SDT compiler;
# see third_party/pceadvance/UPSTREAM.md). Verify the pinned bytes
# and stage them as the payload input.
if [ ! -f "$vendor/pce.gba" ]; then
    echo "Missing vendored PCEAdvance binary at $vendor/pce.gba" >&2
    exit 2
fi
actual=$(sha256sum -- "$vendor/pce.gba" | cut -d' ' -f1)
if [ "$actual" != "$expected_sha256" ]; then
    echo "pce.gba sha256 mismatch: $actual != $expected_sha256" >&2
    exit 2
fi
cp -- "$vendor/pce.gba" "$output"
