#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"

# OMEGA implements browser movement inline; it has no launcher_navigation.h.
# Keep this aggregate on production-backed OMEGA seams rather than compiling
# the obsolete generic helper fixture that was removed from this lane.
bash "$repo_root/scripts/test-launcher-wrap-system-host.sh"
bash "$repo_root/scripts/test-thumbnail-repeat-delay-host.sh"
