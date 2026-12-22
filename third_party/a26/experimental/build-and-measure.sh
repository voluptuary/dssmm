#!/usr/bin/env bash
# Side-project build+measure for the PocketNES-style assembly core.
# Copies ../ (2600gba/) to work/pocketcore-src/ (excluding experimental/),
# overlays mainloop.s + exec_slow_op extraction, builds, and runs the
# single-cell exact gate (Normal/Off/scaling-on) vs the recorded baseline
# CSV when present. The shipped tree is never modified.
#
# Usage: bash 2600gba/experimental/build-and-measure.sh [tag]
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cd "$root"
tag="${1:-run}"
src="$root/work/pocketcore-src"
base="$root/work/perf/pocketcore-$tag"
baseline="$root/work/perf/asm-explore-baseline/results.csv"

source "$root/work/offline/devkitpro/devkitarm.sh"

rm -rf "$src"
mkdir -p "$src"
cp -a "$root/2600gba/." "$src/"
rm -rf "$src/experimental" "$src/prototype.elf" "$src/prototype.gba" "$src/prototype.map"
cp "$here/mainloop.s" "$src/mainloop.s"
for p in "$here"/*.patch; do
  [[ -f "$p" ]] || continue
  patch -d "$src" -p1 < "$p" >/dev/null
  echo "applied patch: $(basename "$p")"
done
python3 "$here/extract_slow_op.py" "$src/cpu.c"
sed -i 's/goomba_font.S/goomba_font.S mainloop.s/' "$src/build.sh"

grep -E "^(\.iwram|\.bss|\.data) " "$src/prototype.map" 2>/dev/null || true
PLUGIN_SOURCE_DIR="$src" bash scripts/build-plugin.sh >/dev/null 2>&1
echo "built: $src/prototype.gba"
grep -E "^(\.iwram|\.bss|\.data) " "$src/prototype.map" || true
sha256sum "$src/prototype.gba"

if [[ -f "$baseline" ]]; then
  rm -rf "$base"
  A26_MATRIX_AUDIO_MODES=OFF ONLY=normal-off-scaling-on \
  BASE_DIR="$base" PLUGIN_SOURCE_DIR="$src" \
    bash scripts/run-atari-performance-matrix.sh 2>&1 | grep -E "normal-off" | head -n 3
  python3 - "$baseline" "$base/results.csv" <<'PY'
import csv, sys
def row(p):
    for r in csv.DictReader(open(p)):
        if r['case'] == 'normal-off-scaling-on':
            return r
b, c = row(sys.argv[1]), row(sys.argv[2])
for tag, r in [('baseline-C', b), ('asm-core', c)]:
    dc = int(r['stop_clk']) - int(r['start_clk'])
    print(tag, r['cycles'], 'cyc/clk', round(int(r['cycles']) / dc, 2), 'fnv', r['fnv64'])
print('fnv_eq', b['fnv64'] == c['fnv64'],
      'state_start_eq', b['state_start'] == c['state_start'],
      'state_stop_eq', b['state_stop'] == c['state_stop'],
      'video_eq', b['video_start'] == c['video_start'] and b['video_stop'] == c['video_stop'])
PY
else
  echo "no baseline CSV at $baseline (run the asm-explore-baseline matrix first)"
fi
