#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
python3 tests/test-de-launch-paths.py
make
python3 tests/test-satoru-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-image-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-gbavid-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-a26-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-pceadvance-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-s8gba-payload.py source/ezkernelnew.c ezfomegade.gba build
python3 tests/test-ngpgba-payload.py source/ezkernelnew.c ezfomegade.gba build
bash scripts/run-host-test-suite.sh
node tests/browser-installer.mjs
for file in docs/manager/js/*.js; do node --check "$file"; done
python3 tests/test-cppcheck-input.py
