#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

gcc -O1 -g -Wall -Wextra -Werror -fshort-enums \
  -ffunction-sections -fdata-sections -fsanitize=address,undefined \
  -fno-pie -no-pie -I "$root" -I "$root/src" \
  "$root/tests/directsave-cache-test.c" "$root/src/save.c" \
  "$root/src/directsave_emu.c" "$root/src/nanoprintf.c" \
  -Wl,--gc-sections -o "$tmp/directsave-cache-test"
"$tmp/directsave-cache-test"
