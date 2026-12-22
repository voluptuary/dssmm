#!/usr/bin/env bash
# upkr_unpack16 returns the output end address, not a size: a caller must
# never compare it with a byte count (a 2026-12 audit change did, breaking
# every in-game-menu install). Guard the contract at the source level.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
if grep -rn -E 'upkr_unpack16\([^;]*\)\s*(!=|==|>=|<=|>|<)' "$root/src" "$root/fatfs" 2>/dev/null; then
  echo "FAIL: upkr_unpack16's return value is compared; it is an end address, not a size." >&2
  exit 1
fi
if ! grep -q 'NOT a byte count' "$root/src/common.h"; then
  echo "FAIL: common.h must document upkr_unpack16's return contract." >&2
  exit 1
fi
printf 'upkr_unpack16 return contract: documented and never compared as a size.\n'
