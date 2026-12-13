#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 "$root/tools/generate-cartridge-icons.py" --check
python3 - "$root/src/menu.c" "$tmp/icon-lookup-under-test.h" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text();a=s.index('static unsigned guessicon(');b=s.index('\n}',a)+2
Path(sys.argv[2]).write_text(s[a:b])
PY
for board in sd lite chis; do
 flags=();case "$board" in lite) flags=(-DSUPERCARD_LITE_IO);; chis) flags=(-DSUPPORT_NORGAMES);; esac
 gcc -O1 -g -fsanitize=address,undefined -fno-pie -no-pie -ffunction-sections -fdata-sections "${flags[@]}" \
  -I "$tmp" -I "$root/src" "$root/tests/cartridge-icons-test.c" "$root/src/util.c" \
  -Wl,--gc-sections -o "$tmp/test"
 "$tmp/test" "$root/assets/icons/gamegear.rgb555" "$root/assets/icons/pce.rgb555" "$root/assets/icons/ngp.rgb555" "$root/assets/icons/ngpc.rgb555" "$root/assets/icons/a26.rgb555" "$root/assets/icons/video.rgb555" "$root/assets/icons/image.rgb555" "$root/assets/icons/sg.rgb555" "$root/assets/icons/sc.rgb555" "$root/assets/icons/col.rgb555" "$root/assets/icons/music.rgb555"
done
