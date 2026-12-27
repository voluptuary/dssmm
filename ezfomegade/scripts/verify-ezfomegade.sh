#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
python3 tests/test-de-launch-paths.py
python3 tests/test-nor-pipeline-runner.py
make

# Full ARM-preprocessed cppcheck overlaps the rest of the verifier
# (the giant kernel unit takes minutes single-threaded; AIR parity).
mkdir -p build
python3 scripts/check-kernel-cppcheck.py >build/cppcheck.log 2>&1 &
cppcheck_pid=$!
# Closest-to-hardware boot pipeline (host bootloader extraction +
# cart-boundary bridge in mGBA with memory canaries). Previously
# ungated; gated 2026-12-10 per the repo-wide harness audit. Captures
# always run under xvfb-run, never the caller's display.
SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" python3 scripts/build-boot-harness.py \
    --capture build-boot-harness/boot-capture.png
python3 scripts/build-boot-harness.py --fragment \
    --out build-boot-harness/ezfomegade-boot-harness-fragmented.gba
python3 tests/test-satoru-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-image-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-gbavid-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-a26-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-pceadvance-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-s8gba-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-ngpgba-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-gbamp3-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-gbatxt-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-latin1-lfn.py
python3 tests/test-gbk-utf8-abi.py
python3 tests/test-plugin-priority.py
bash scripts/run-host-test-suite.sh
node tests/browser-installer.mjs
for file in docs/manager/js/*.js; do node --check "$file"; done
python3 tests/test-cppcheck-input.py
cppcheck_status=0
wait "$cppcheck_pid" || cppcheck_status=$?
cat build/cppcheck.log
if ((cppcheck_status)); then
    exit "$cppcheck_status"
fi
