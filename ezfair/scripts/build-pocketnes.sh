#!/usr/bin/env bash
set -euo pipefail

output=$(realpath -m "$1")
script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
vendor=$(cd -- "$script_dir/../../third_party/pocketnes" && pwd)
payloads=$(cd -- "$script_dir/../../third_party/payloads" && pwd)
expected_sha256=6ee9fbdf2f934ae66aa9a7803451f7515dcabb30f1b4c6291c42cca646beb502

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
cp -- "$payloads/nes.gba" "$output"
rm -f "${output%.gba}.elf"
