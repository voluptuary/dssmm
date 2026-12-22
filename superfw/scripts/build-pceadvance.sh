#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
vendor=$(cd -- "$script_dir/../../third_party/pceadvance" && pwd)
payloads=$(cd -- "$script_dir/../../third_party/payloads" && pwd)
expected_sha256=8ba9407e58b193ae39e7893d14a18ffc58e623ba352d3dea49be8b34364a372d

# Binary-only vendoring: no reproducible source build exists in the
# devcontainer (upstream needs the original SDT compiler; see
# third_party/pceadvance/UPSTREAM.md). Verify the pinned bytes and
# stage them as the payload input. SuperFW now bundles this same
# pogo.gba v7.7.3 binary through the portable PogoShell loader,
# replacing the scptch PCEAdvance native build.
if [ ! -f "$payloads/pce.gba" ]; then
    echo "Missing vendored PCEAdvance binary at $payloads/pce.gba" >&2
    exit 2
fi
actual=$(sha256sum -- "$payloads/pce.gba" | cut -d' ' -f1)
if [ "$actual" != "$expected_sha256" ]; then
    echo "pce.gba sha256 mismatch: $actual != $expected_sha256" >&2
    exit 2
fi
python3 "$payloads/check-payload.py" pceadvance "$vendor" "$payloads/pce.gba"
cp -- "$payloads/pce.gba" "$output"
