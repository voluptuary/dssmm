#!/usr/bin/env bash
set -euo pipefail
repo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_dir"
python3 tests/test-blue-launch-paths.py
python3 tests/test-latin1-lfn.py
python3 tests/test-gbk-utf8-abi.py
python3 tests/test-plugin-priority.py
python3 tests/test-patch-file-directory.py
make

# Full ARM-preprocessed cppcheck overlaps the rest of the verifier
# (the giant kernel unit takes minutes single-threaded; AIR parity).
mkdir -p targets/blue/build
python3 scripts/check-kernel-cppcheck.py >targets/blue/build/cppcheck.log 2>&1 &
cppcheck_pid=$!
# Closest-to-hardware boot pipeline (host bootloader extraction +
# cart-boundary bridge in mGBA with memory canaries). Previously
# ungated; gated 2026-12-10 per the repo-wide harness audit. Captures
# always run under xvfb-run, never the caller's display.
SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" python3 scripts/build-boot-harness.py \
    --capture targets/blue/build-boot-harness/boot-capture.png
python3 scripts/build-boot-harness.py --fragment \
    --out targets/blue/build-boot-harness/ezbluekernel-boot-harness-fragmented.gba
python3 tests/test-satoru-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-image-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-a26-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-pceadvance-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-gbavid-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-s8gba-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-ngpgba-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-gbamp3-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
python3 tests/test-gbatxt-payload.py targets/blue/source/ezbluekernel.c \
    targets/blue/ezbluekernel-development.gba targets/blue/build
# `make check` gates BLUE's board-specific NOR, packaging, load, and update
# fixtures. Common patch and background tests run in the ordered shared suite.
make check
# Shared DE-layout functional tests run in the canonical 33-test order inside
# test-blue-ui.sh's staged root (BLUE sources copied to source/,
# ezbluekernel.c aliased to ezkernelnew.c). Its native launch/menu fixtures
# are part of that same ordered suite.
bash scripts/test-blue-ui.sh
bash scripts/test-popup-chrome-host.sh
python3 - <<'PY'
from pathlib import Path
import importlib.util
import os
import subprocess

root = Path.cwd()
spec = importlib.util.spec_from_file_location('blue_packer', root / 'scripts/pack-blue-kernel.py')
packer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packer)
code = root / 'targets/blue/ezbluekernel-development.gba'
linked = packer.pack(code.read_bytes(), elf=code.with_suffix('.elf'))
print(f'BLUE firmware-free stock-size image verified in memory: {len(linked)} bytes; no update distributed.')

nm = Path(os.environ['DEVKITARM']) / 'bin/arm-none-eabi-nm'
symbols = {}
for line in subprocess.check_output([str(nm), '-n', str(code.with_suffix('.elf'))], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
heap_start, heap_end = symbols['__eheap_start'], symbols['__eheap_end']
iwram_end, stack = symbols['__iwram_overlay_end'], symbols['__sp_usr']
assert 0x02000000 <= heap_start < heap_end <= 0x02040000
assert 0x03000000 <= iwram_end < symbols['__sp_irq'] <= 0x03008000
assert symbols['__sp_irq'] - iwram_end >= 1024
assert stack == 0x0203F000 and heap_end <= stack - 0x3000
irq_gap = symbols['__sp_irq'] - iwram_end
print(f'BLUE static layout: EWRAM heap {heap_end - heap_start}; IWRAM-to-IRQ-SP gap {irq_gap}.')
print('Not a runtime allocation/stack bound or hardware compatibility result.')
PY
cppcheck_status=0
wait "$cppcheck_pid" || cppcheck_status=$?
cat targets/blue/build/cppcheck.log
if ((cppcheck_status)); then
    exit "$cppcheck_status"
fi
