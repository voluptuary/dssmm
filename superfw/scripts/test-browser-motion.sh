#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd "$(dirname "$0")/.." && pwd)"
test_dir="$(mktemp -d)"
trap 'rm -rf "$test_dir"' EXIT
gcc -O2 -Wall -Wextra -Werror -I "$project_root/src" \
  "$project_root/tests/browser-motion-test.c" "$project_root/src/browser_carousel.c" \
  -o "$test_dir/browser-motion-test"
"$test_dir/browser-motion-test"
gcc -O2 -Wall -Wextra -Werror -I "$project_root/src" \
  "$project_root/tests/carousel-effects-test.c" "$project_root/src/browser_carousel.c" \
  "$project_root/src/artwork.c" -o "$test_dir/carousel-effects-test"
"$test_dir/carousel-effects-test"
printf 'All transition frames preserve transparent artwork, rounded corners and borders.\n'
grep -Fq 'browser_motion_advance(&browser_motion, browser_motion_offset, fcnt ? 1 : 0)' "$project_root/src/menu.c"
if grep -Fq 'browser_motion_advance(&browser_motion, browser_motion_offset, fcnt)' "$project_root/src/menu.c"; then
  echo 'Carousel motion must advance one step per rendered frame.' >&2
  exit 1
fi
printf 'Carousel motion retargeting, frame steps and bounds passed.\n'
python3 "$project_root/tests/test-browser-fixtures.py"
