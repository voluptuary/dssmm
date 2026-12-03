#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

for board in sd lite chis; do
  board_flags=()
  case "$board" in
    lite) board_flags+=(-DSUPERCARD_LITE_IO) ;;
    chis) board_flags+=(-DSUPERCHIS_IO) ;;
  esac

  gcc -O1 -g -Wall -Wextra -Werror -fshort-enums "${board_flags[@]}" \
    -ffunction-sections -fdata-sections -fsanitize=address,undefined \
    -fno-pie -no-pie -I "$root" -I "$root/src" \
    "$root/tests/directsave-cache-test.c" "$root/src/save.c" \
    "$root/src/directsave_emu.c" "$root/src/nanoprintf.c" \
    -Wl,--gc-sections -o "$tmp/save-transfer-test-$board"
  "$tmp/save-transfer-test-$board"
done
