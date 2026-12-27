#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT

python3 - "$repo_root/targets/blue/source/ezbluekernel.c" "$test_tmp/system-lookup.impl.h" <<'PY'
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
names = (
    "Launcher_IsSystemPath",
    "Launcher_FindFavouriteFullPath",
    "Launcher_LoadThumbnailForPath",
)
parts = []
for name in names:
    match = re.search(
        r"^static [^{;]*\b" + name + r"\([^;]*?\)\n\{.*?^\}",
        source,
        re.M | re.S,
    )
    if not match:
        raise SystemExit("missing production function: " + name)
    parts.append(match.group())
Path(sys.argv[2]).write_text("\n\n".join(parts) + "\n")
PY

gcc -std=gnu99 -O2 -Wall -Wextra -Werror \
    -DFUNCTION_FILE="\"$test_tmp/system-lookup.impl.h\"" \
    "$repo_root/tests/system-path-lookup-host.c" \
    -o "$test_tmp/system-path-lookup-host"
"$test_tmp/system-path-lookup-host"
