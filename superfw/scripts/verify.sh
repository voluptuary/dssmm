#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
parallel_build_root=""
parallel_sd_pid=""
parallel_lite_pid=""
parallel_logs_emitted=0

cleanup_parallel_builds() {
  local exit_status=$?
  if [[ -n "$parallel_sd_pid" ]]; then wait "$parallel_sd_pid" || true; fi
  if [[ -n "$parallel_lite_pid" ]]; then wait "$parallel_lite_pid" || true; fi
  if [[ -n "$parallel_build_root" ]]; then
    git -C "$project_root" worktree remove --force "$parallel_build_root/sd" >/dev/null 2>&1 || true
    git -C "$project_root" worktree remove --force "$parallel_build_root/lite" >/dev/null 2>&1 || true
    rmdir "$parallel_build_root" 2>/dev/null || true
    parallel_build_root=""
  fi
  if ((exit_status != 0 && !parallel_logs_emitted)); then
    for log in "$project_root/build/verify-superfw-sd-parallel.log" \
               "$project_root/build/verify-superfw-lite-parallel.log"; do
      if [[ -f "$log" ]]; then cat "$log"; fi
    done
    parallel_logs_emitted=1
  fi
}
trap cleanup_parallel_builds EXIT

build_boards() {
  local repo_root dirty_tree source_commit sd_status lite_status
  repo_root="$(git -C "$project_root" rev-parse --show-toplevel)"
  dirty_tree="$(git -C "$repo_root" status --porcelain --untracked-files=normal)"
  if [[ -n "$dirty_tree" ]] || ! command -v flock >/dev/null 2>&1; then
    if [[ -n "$dirty_tree" ]]; then
      echo "Dirty checkout: building boards sequentially to include working-tree changes."
    else
      echo "flock is unavailable: building boards sequentially to protect the shared Satoru cache."
    fi
    for board in sd lite chis; do
      if [[ "$board" == chis ]]; then
        bash "$project_root/scripts/build.sh" "$board"
      else
        DSSMM_BUILD_TESTS=board bash "$project_root/scripts/build.sh" "$board"
      fi
    done
    if [[ -z "$dirty_tree" ]]; then
      python3 "$project_root/scripts/check-build-set.py"
    fi
    return
  fi

  source_commit="$(git -C "$repo_root" rev-parse HEAD)"
  parallel_build_root="$(mktemp -d "${TMPDIR:-/tmp}/dssmm-superfw-verify.XXXXXX")"
  git -C "$repo_root" worktree add --quiet --detach "$parallel_build_root/sd" "$source_commit"
  git -C "$repo_root" worktree add --quiet --detach "$parallel_build_root/lite" "$source_commit"
  python3 - "$repo_root" "$project_root" "$parallel_build_root" <<'PY'
import os
from pathlib import Path
import shutil
import subprocess
import sys

repo_root, project_root, worktree_root = map(Path, sys.argv[1:])
project_path = project_root.relative_to(repo_root)
tracked = subprocess.check_output(
    ['git', 'ls-files', '--cached', '-z', '--', str(project_path)],
    cwd=repo_root).split(b'\0')

# Git may normalize text files on checkout; mirror exact source bytes for parity.
for item in tracked:
    if not item:
        continue
    relative = Path(os.fsdecode(item))
    source = repo_root / relative
    for board in ('sd', 'lite'):
        destination = worktree_root / board / relative
        if source.is_symlink():
            target = os.readlink(source)
            if not destination.is_symlink() or os.readlink(destination) != target:
                if destination.exists() or destination.is_symlink():
                    destination.unlink()
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.symlink_to(target)
        elif source.is_file() and (
            not destination.is_file()
            or destination.is_symlink()
            or source.read_bytes() != destination.read_bytes()
        ):
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, destination)
            shutil.copystat(source, destination, follow_symlinks=False)
PY
  python3 - "$repo_root" "$project_root" "$parallel_build_root" <<'PY'
import os
from pathlib import Path
import shutil
import subprocess
import sys

repo_root, project_root, worktree_root = map(Path, sys.argv[1:])
project_path = project_root.relative_to(repo_root)
tracked = subprocess.check_output(
    ['git', 'ls-files', '--cached', '-z', '--', str(project_path)],
    cwd=repo_root).split(b'\0')

# Git may normalize text files on checkout; mirror exact source bytes for parity.
for item in tracked:
    if not item:
        continue
    relative = Path(os.fsdecode(item))
    source = repo_root / relative
    for board in ('sd', 'lite'):
        destination = worktree_root / board / relative
        if source.is_symlink():
            target = os.readlink(source)
            if not destination.is_symlink() or os.readlink(destination) != target:
                if destination.exists() or destination.is_symlink():
                    destination.unlink()
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.symlink_to(target)
        elif source.is_file() and (
            not destination.is_file()
            or destination.is_symlink()
            or source.read_bytes() != destination.read_bytes()
        ):
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, destination)
            shutil.copystat(source, destination, follow_symlinks=False)
PY
  mkdir -p "$project_root/build"
  (
    cd "$parallel_build_root/sd/superfw"
    DSSMM_BUILD_TESTS=board bash scripts/build.sh sd
  ) > "$project_root/build/verify-superfw-sd-parallel.log" 2>&1 &
  parallel_sd_pid=$!
  (
    cd "$parallel_build_root/lite/superfw"
    DSSMM_BUILD_TESTS=board bash scripts/build.sh lite
  ) > "$project_root/build/verify-superfw-lite-parallel.log" 2>&1 &
  parallel_lite_pid=$!

  echo "Building SD and Lite in isolated worktrees while Chis uses the main checkout."
  bash "$project_root/scripts/build.sh" chis

  if wait "$parallel_sd_pid"; then sd_status=0; else sd_status=$?; fi
  parallel_sd_pid=""
  if wait "$parallel_lite_pid"; then lite_status=0; else lite_status=$?; fi
  parallel_lite_pid=""
  cat "$project_root/build/verify-superfw-sd-parallel.log"
  cat "$project_root/build/verify-superfw-lite-parallel.log"
  parallel_logs_emitted=1
  if ((sd_status != 0 || lite_status != 0)); then
    echo "An isolated SuperFW SD/Lite build failed." >&2
    return 1
  fi

  for board in sd lite; do
    mkdir -p "$project_root/build/$board"
    cp "$parallel_build_root/$board/superfw/build/$board/superfw.fw" "$project_root/build/$board/superfw.fw"
    cp "$parallel_build_root/$board/superfw/build/$board/build-info.json" "$project_root/build/$board/build-info.json"
  done
  python3 "$project_root/scripts/check-build-set.py"
  cleanup_parallel_builds
}

for tool in arm-none-eabi-gcc arm-none-eabi-g++ gcc g++ lcov; do
  command -v "$tool" >/dev/null || { echo "Missing required validation tool: $tool" >&2; exit 2; }
done
bash "$project_root/scripts/test-theme-settings.sh"
bash "$project_root/scripts/test-settings-io.sh"
bash "$project_root/scripts/test-clean-list.sh"
bash "$project_root/scripts/test-recents.sh"
bash "$project_root/scripts/test-recent-artwork.sh"
bash "$project_root/scripts/test-carousel-source.sh"
bash "$project_root/scripts/test-fileutil-boundaries.sh"
bash "$project_root/scripts/test-patchengine-bounds.sh"
bash "$project_root/scripts/test-nds-loader.sh"
bash "$project_root/scripts/test-loader-layout.sh"
bash "$project_root/scripts/test-nor-launch.sh"
bash "$project_root/scripts/test-pogo-plugins.sh"
bash "$project_root/scripts/test-native-emulator-transfer.sh"
python3 "$project_root/scripts/test-pogo-adapters.py"
python3 "$project_root/scripts/test-pogo-reset-arm.py"
python3 "$project_root/scripts/test-pogo-return-arm.py"
python3 "$project_root/scripts/test-pogo-boot-arm.py"
python3 "$project_root/scripts/test-icon-resources-arm.py"
bash "$project_root/scripts/test-emulator-recovery.sh"
bash "$project_root/scripts/test-cartridge-icons.sh"
bash "$project_root/scripts/test-start-corners.sh"
bash "$project_root/scripts/test-topbar.sh"
bash "$project_root/scripts/test-settings-highlight.sh"
bash "$project_root/scripts/test-update-unlock.sh"
bash "$project_root/scripts/test-system-layout.sh"
python3 "$project_root/tests/test-firmware-limits.py"
bash "$project_root/scripts/test-letter-folder-pack.sh"
bash "$project_root/scripts/test-dssmm-font.sh"
bash "$project_root/scripts/test-dssmm-background.sh"
bash "$project_root/scripts/test-dssmm-panel.sh"
python3 "$project_root/tests/test-preview-pixels.py"
bash "$project_root/scripts/test-launcher-navigation.sh"
bash "$project_root/scripts/test-launcher-profile.sh"
bash "$project_root/scripts/test-load-feedback.sh"
bash "$project_root/scripts/test-load-popup-visuals.sh"
bash "$project_root/scripts/test-artwork.sh"
bash "$project_root/scripts/test-ingame-selection.sh"
bash "$project_root/scripts/test-browser-motion.sh"
bash "$project_root/scripts/test-carousel-cache.sh"
bash "$project_root/scripts/test-fast-carousel-pages.sh"
bash "$project_root/scripts/test-browser-navigation.sh"
build_boards
bash "$project_root/scripts/test-native-settings-mgba.sh"
DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash "$project_root/scripts/test-native-nor-carousel-mgba.sh"
DSSMM_PREVIEW_SAVE_CAROUSEL=1 DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash "$project_root/scripts/test-native-nor-carousel-mgba.sh"
bash "$project_root/scripts/test-native-recent-carousel-mgba.sh"
bash "$project_root/scripts/test-plugin-preview-mgba.sh"
bash "$project_root/scripts/test-satoru-mgba.sh"
python3 "$project_root/tools/pack-dssmm-resources.py" --check
make -C "$project_root/tests" clean
make -C "$project_root/tests" all
