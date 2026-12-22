#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
vendor=$(cd -- "$script_dir/../../third_party/pocketnes" && pwd)
payloads=$(cd -- "$script_dir/../../third_party/payloads" && pwd)
expected_sha256=072ccf08176d0944b5bb1895d7eb6240dc7d4be8141305c42291ad6c6e7020de

# Release-binary vendoring: stage the pinned upstream pocketnes-v9.99
# release bytes (hardware-validated probe-disabled candidate; see
# third_party/pocketnes/UPSTREAM.md). The vendored source tree is kept
# for provenance/rebuilds; this container's devkitARM rebuild drifts
# from the release bytes, so verify and copy instead of building.
if [ ! -f "$payloads/nes.gba" ]; then
    echo "Missing vendored PocketNES binary at $payloads/nes.gba" >&2
    exit 2
fi
actual=$(sha256sum -- "$payloads/nes.gba" | cut -d' ' -f1)
if [ "$actual" != "$expected_sha256" ]; then
    echo "PocketNES sha256 mismatch: $actual != $expected_sha256" >&2
    exit 2
fi
# The staged payload must report the vendored source version: a source roll
# that forgot to refresh the binary once shipped a stale PocketNES.
version=$(sed -n 's/^#define VERSION_NUMBER "\([0-9.]*\)".*/\1/p' "$vendor/src/config.h" | head -1)
if [ -n "$version" ] && ! grep -aq "PocketNES $version" "$payloads/nes.gba"; then
    echo "PocketNES payload does not report $version (stale staged binary)" >&2
    exit 2
fi
python3 "$payloads/check-payload.py" pocketnes "$vendor" "$payloads/nes.gba"
cp -- "$payloads/nes.gba" "$output"
rm -f "${output%.gba}.elf"
