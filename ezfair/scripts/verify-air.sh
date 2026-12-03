#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

# Build the isolated payload first so layout and linked-symbol checks run
# against the same bytes as the structural verifier.
make -B BUILD=build-verify TARGET=ezairverify \
    OUTPUT="$PWD/build-verify/ezairverify"
python3 scripts/verify_air_payload.py build-verify/ezairverify.gba \
    --elf build-verify/ezairverify.elf
python3 tests/test-air-payload.py

# The host suite holds the same generic checks as the DE lane, adapted to
# AIR's stock UI, ff16 and one-SD hardware model.
bash scripts/run-host-test-suite.sh

# Test real package bytes when a local input is present. The host suite
# covers synthetic inputs; this verifier never downloads assets.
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
print("AIR package smoke: payload, zero padding, UI and pinned LX16 tail verified")
PYTHON
fi

python3 tests/test-cppcheck-input.py
python3 scripts/check-kernel-cppcheck.py
