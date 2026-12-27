#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^void FormatNor\(/{p=1} p{print} p&&/^}/{exit}' \
	"$repo_root/source/NORflash_OP.c" > "$tmp/omega-format.impl.h"
if [[ ! -s "$tmp/omega-format.impl.h" ]]; then
	echo "FAIL: could not extract FormatNor()" >&2
	exit 1
fi
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -fsanitize=undefined \
	-I"$tmp" "$repo_root/tests/omega/nor-format.c" -o "$tmp/test"
"$tmp/test"
