#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
task_dir="$(mktemp -d)"
trap 'rm -rf "$task_dir"' EXIT

python3 - "$repo_root/source/ezkernelnew.c" "$task_dir/readers.inc" <<'PY'
import pathlib
import re
import sys

source = pathlib.Path(sys.argv[1]).read_text()
name = "Launcher_ReadWrapAroundSetting"
match = re.search(r"^static [^\n]+ " + name + r"\([^\n]*\)\n\{", source, re.M)
if not match:
    raise SystemExit(f"could not extract {name}")
end = source.index("\n}", match.end()) + 2
pathlib.Path(sys.argv[2]).write_text(source[match.start():end])
PY

cc -std=c99 -Wall -Wextra -Werror -I "$repo_root/source" -I "$task_dir" \
	"$repo_root/tests/upstream-ui-host.c" -o "$task_dir/test"
"$task_dir/test"
