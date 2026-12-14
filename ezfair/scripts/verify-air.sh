#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

# Build the isolated payload first so layout and linked-symbol checks run
# against the same bytes as the structural verifier.
make BUILD=build-verify TARGET=ezairverify \
    OUTPUT="$PWD/build-verify/ezairverify"
python3 scripts/verify_air_payload.py build-verify/ezairverify.gba \
    --elf build-verify/ezairverify.elf
python3 tests/test-air-payload.py
python3 tests/test-latin1-lfn.py
python3 tests/test-gbk-utf8-abi.py
python3 tests/test-plugin-priority.py

# Full ARM-preprocessed cppcheck overlaps the rest of the verifier:
# the giant kernel unit alone takes ~2 minutes single-threaded, which
# otherwise serializes at the end. Same analysis, same failure gate.
mkdir -p build-verify
python3 scripts/check-kernel-cppcheck.py >build-verify/cppcheck.log 2>&1 &
cppcheck_pid=$!

# Test real package bytes when a local input is present. The host suite
# covers synthetic inputs; this verifier never downloads assets.
fixture_assets=""
if [ -n "${AIR_ASSETS:-}" ]; then
    python3 scripts/package_air.py build-verify/ezairverify.gba \
        build-verify/ezairkernel.bin --assets "$AIR_ASSETS"
elif [ -n "${AIR_UPSTREAM:-}" ] || [ -f .upstream/image.bin ]; then
    python3 scripts/package_air.py build-verify/ezairverify.gba \
        build-verify/ezairkernel.bin --dssmm --upstream "${AIR_UPSTREAM:-.upstream/image.bin}"
else
    echo "AIR package smoke: skipped (no local pinned upstream image.bin)"
fi
if [ -n "${AIR_ASSETS:-}${AIR_UPSTREAM:-}" ] || [ -f .upstream/image.bin ]; then
    PYTHONPATH=scripts python3 - <<'PYTHON'
import os
from pathlib import Path

from package_air import ASSET_OFFSET, read_upstream, verify_asset

payload = Path("build-verify/ezairverify.gba").read_bytes()
package = Path("build-verify/ezairkernel.bin").read_bytes()
assets = package[ASSET_OFFSET:]
verify_asset(assets)
assert package[:ASSET_OFFSET] == payload.ljust(ASSET_OFFSET, b"\0")
if os.environ.get("AIR_ASSETS"):
    assert assets == Path(os.environ["AIR_ASSETS"]).read_bytes()
else:
    from air_theme import apply_theme

    upstream = read_upstream(Path(os.environ.get("AIR_UPSTREAM") or ".upstream/image.bin"))
    assert assets == apply_theme(upstream)
    Path("build-verify/fixture-image.bin").write_bytes(assets)
print("AIR package smoke: payload, zero padding, UI and pinned LX16 tail verified")
PYTHON
    if [ -z "${AIR_ASSETS:-}" ]; then
        fixture_assets="$PWD/build-verify/fixture-image.bin"
    fi
fi

# Closest-to-hardware boot/package pipelines: host bootloader extraction
# plus the cart-boundary bridge running the shipped bytes in mGBA, with
# memory canaries. These were previously ungated (documentation-only
# references); the 2026-12-10 hardware audit found the SD fixture alone
# cannot see page-remap, FPGA-update or install-path faults. Captures
# always run under xvfb-run (never the caller's display).
harness_pids=()
if [ -n "${AIR_ASSETS:-}${AIR_UPSTREAM:-}" ] || [ -f .upstream/image.bin ]; then
    export SDL_AUDIODRIVER=dummy
    # Boot/package harness captures overlap the host suite below
    # (separate build-verify outputs; same pattern as DE fixtures).
    (
        xvfb-run -a python3 scripts/build-air-boot-harness.py \
            --package build-verify/ezairkernel.bin \
            --capture build-verify/boot-harness-capture.png &&
        python3 scripts/build-air-boot-harness.py \
            --package build-verify/ezairkernel.bin --fragment \
            --out build-verify/boot-harness-fragmented.gba
    ) >build-verify/boot-harness.log 2>&1 &
    harness_pids+=($!)
    (
        xvfb-run -a python3 scripts/build-air-package-harness.py \
            --package build-verify/ezairkernel.bin \
            --payload-gba build-verify/ezairverify.gba \
            --populated --fragment \
            --capture build-verify/package-harness-capture.png
    ) >build-verify/package-harness.log 2>&1 &
    harness_pids+=($!)
fi

# Pixel assertions assume the DSSMM theme. Replay its exact packaged bytes
# when available, or use synthetic assets for offline CI and custom packages.
AIR_TEST_ASSETS="$fixture_assets" bash scripts/run-host-test-suite.sh

python3 tests/test-cppcheck-input.py
for harness_pid in "${harness_pids[@]}"; do
    wait "$harness_pid"
done
cppcheck_status=0
wait "$cppcheck_pid" || cppcheck_status=$?
cat build-verify/cppcheck.log
if ((cppcheck_status)); then
    exit "$cppcheck_status"
fi
