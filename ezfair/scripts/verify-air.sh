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

# Package assembly is offline-tested by test-air-payload.py with a synthetic
# asset. When the pinned upstream image.bin is available locally, also verify
# the real installable package layout and payload/asset boundaries.
asset="${AIR_ASSETS:-}"
for candidate in "$asset" \
    /tmp/dssmm-ezairkernel-upstream/image.bin \
    /tmp/opencode/ezair-upstream/image.bin; do
  if [ -n "$candidate" ] && [ -f "$candidate" ]; then
    asset="$candidate"
    break
  fi
  asset=""
done
if [ -n "$asset" ]; then
  mkdir -p build-verify
  python3 scripts/package_air.py build-verify/ezairverify.gba \
      build-verify/ezairkernel.bin --assets "$asset"
  python3 -c "from pathlib import Path; p=Path('build-verify/ezairverify.gba').read_bytes(); k=Path('build-verify/ezairkernel.bin').read_bytes(); a=Path('$asset').read_bytes(); assert k[:len(p)]==p; assert all(b==0 for b in k[len(p):0x100000]); assert k[0x100000:]==a; print('AIR package smoke: layout OK')"
  echo "AIR package smoke: assembled and verified with pinned local asset"
else
  echo "AIR package smoke: skipped (no local pinned upstream image.bin)"
fi

python3 tests/test-cppcheck-input.py
python3 scripts/check-kernel-cppcheck.py
