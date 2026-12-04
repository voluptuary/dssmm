#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root/source/Ezcard_OP.c" "$work/air-sd-transfer.h" <<'PY'
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("u32 IWRAM_CODE Read_SD_sectors(")
end = source.index("u16 IWRAM_CODE Read_S98NOR_ID(", start)
transfer = source[start:end]
transfer = re.sub(r"\*\(vu16 \*\)(0x[0-9a-fA-F]+)", r"(*register_at(\1))", transfer)
transfer = transfer.replace("(void*)0x9E00000", "data_window")
Path(sys.argv[2]).write_text(transfer)
PY
cc -std=c99 -Wall -Wextra -Werror -I"$work" "$root/tests/air-sd-transfer-host.c" -o "$work/test"
"$work/test"
