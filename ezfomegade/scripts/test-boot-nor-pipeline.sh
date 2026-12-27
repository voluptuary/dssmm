#!/usr/bin/env bash
# Boot-pipeline NOR panel fixtures: real kernel menus over a virtual SD
# image with mocked NOR flash (see tests/boot-bridge.c). Invoked as a
# script file so xvfb-run's ready-signal handling works as in the
# preview fixture; never wrap this in bash -c.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$root/build"
SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy flock "$root/build/xvfb.lock" xvfb-run -a -s "-screen 0 1280x1024x24 -noreset" python3 "$root/scripts/test-boot-nor-pipeline.py" "$@"
