#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root"
python3 tests/test-launch-name-resolution.py
python3 tests/test-latin1-lfn.py
python3 tests/test-gbk-utf8-abi.py
python3 tests/test-plugin-priority.py
# Single production kernel build, shared by the boot harness (which
# auto-detects omega-port.gba) and the payload tests below. This
# replaces the former pair of full builds (default make plus a
# separate BUILD=build-omega compile of the same sources).
make BUILD=build-omega TARGET=omega-port

# Full ARM-preprocessed cppcheck overlaps the rest of the verifier
# (the giant kernel unit takes minutes single-threaded; AIR parity).
mkdir -p build-omega
python3 scripts/check-kernel-cppcheck.py >build-omega/cppcheck.log 2>&1 &
cppcheck_pid=$!
# Closest-to-hardware boot pipeline (host bootloader extraction +
# cart-boundary bridge in mGBA with memory canaries). Previously
# ungated; gated 2026-12-10 per the repo-wide harness audit. Captures
# always run under xvfb-run, never the caller's display.
# The harness extracts the production kernel file, so always rebuild it
# first (a stale/manual build must never be attested by this gate).
SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" python3 scripts/build-boot-harness.py \
    --capture build-boot-harness/boot-capture.png
python3 scripts/build-boot-harness.py --fragment \
    --out build-boot-harness/ezfomega-boot-harness-fragmented.gba
# Host suite (DE pattern): the heavy fixtures (artwork-draw,
# native-launch, menu-preview) run in background parallel with the
# small host checks in scripts/test-*.sh.
bash scripts/run-host-test-suite.sh
python3 tests/test-cppcheck-input.py
omega_test_dir="$(mktemp -d)"
trap 'rm -rf "$omega_test_dir"' EXIT
"${CC:-cc}" -std=c99 -O1 -Wall -Wextra -Werror -Isource tests/omega/languages.c -o "$omega_test_dir/languages"
"$omega_test_dir/languages"
python3 tests/test-satoru-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-image-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-a26-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-pceadvance-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-gbavid-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-s8gba-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-ngpgba-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-gbamp3-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-gbatxt-payload.py source/ezkernelnew.c omega-port.gba build-omega
python3 tests/test-omega-splash.py
python3 tests/test-omega-index.py
python3 tests/test-omega-launch-copy.py
python3 tests/test-omega-nor-artwork.py
python3 tests/test-omega-plugin-policy.py
python3 - <<'PY'
from pathlib import Path
size=Path('omega-port.gba').stat().st_size
assert 0 < size <= 2097152
print(f'Original Omega development image: {size} bytes, {2097152-size} bytes headroom; hardware untested.')
PY
cppcheck_status=0
wait "$cppcheck_pid" || cppcheck_status=$?
cat build-omega/cppcheck.log
if ((cppcheck_status)); then
    exit "$cppcheck_status"
fi
