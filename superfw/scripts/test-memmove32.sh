#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
gcc -O1 -g -Wall -Wextra -Werror -Wno-sign-compare -fsanitize=address,undefined -fno-pie -no-pie \
 -I "$root/src" "$root/tests/memmove32-test.c" "$root/src/util.c" \
 -ffunction-sections -fdata-sections -Wl,--gc-sections -o "$tmp/test"
"$tmp/test"
