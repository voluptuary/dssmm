#!/bin/sh
# Exercise BLUE's production code-size boundary at the fixed resource offset.
set -eu

repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
python3 - "$repo_root/scripts/pack-blue-kernel.py" <<'PY'
import importlib.util
import sys

spec = importlib.util.spec_from_file_location("blue_packer", sys.argv[1])
packer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packer)

packer.check_code(bytes(packer.RESOURCE_OFFSET))
for size in (0, 0xBF, packer.RESOURCE_OFFSET + 1):
    try:
        packer.check_code(bytes(size))
    except ValueError:
        continue
    raise AssertionError(f"BLUE accepted invalid code size {size}")
print(
    "BLUE kernel size guard: minimum header and exact 1 MiB resource "
    "boundary accepted; undersized/oversized code rejected."
)
PY
