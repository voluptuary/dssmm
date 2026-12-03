#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
sh scripts/test-launcher-navigation-host.sh
python3 tests/test-air-payload.py
make -B BUILD=build-verify TARGET=ezairverify \
    OUTPUT="$PWD/build-verify/ezairverify"
python3 scripts/verify_air_payload.py build-verify/ezairverify.gba \
    --elf build-verify/ezairverify.elf
bash scripts/test-air-sd-mgba.sh
