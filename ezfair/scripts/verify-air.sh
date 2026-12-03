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

python3 tests/test-cppcheck-input.py
python3 scripts/check-kernel-cppcheck.py
