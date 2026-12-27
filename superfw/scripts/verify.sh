#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
selected_board="${1:-all}"
case "$selected_board" in
  all|sd|lite|chis) ;;
  *) echo "Usage: $0 [sd|lite|chis]" >&2; exit 2 ;;
esac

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

build_boards_sequentially() {
  local board
  for board in sd lite chis; do
    if [[ "$board" == chis ]]; then
      DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=full bash "$project_root/scripts/build.sh" "$board"
    else
      DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=board bash "$project_root/scripts/build.sh" "$board"
    fi
  done
}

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
    build_boards_sequentially
    python3 "$project_root/scripts/check-build-set.py" --working-tree
    return
  fi

  source_commit="$(git -C "$repo_root" rev-parse HEAD)"
  parallel_build_root="$(mktemp -d "${TMPDIR:-/tmp}/dssmm-superfw-verify.XXXXXX")"
  git -C "$repo_root" worktree add --quiet --detach "$parallel_build_root/sd" "$source_commit"
  git -C "$repo_root" worktree add --quiet --detach "$parallel_build_root/lite" "$source_commit"
  if ! python3 - "$project_root" "$parallel_build_root" <<'PY'
import hashlib
from pathlib import Path
import subprocess
import sys

project_root, worktree_root = map(Path, sys.argv[1:])

def source_fingerprint(root):
    names = subprocess.check_output(
        ['git', 'ls-files', '--cached', '--others', '--exclude-standard', '.'],
        cwd=root, text=True).splitlines()
    fingerprint = hashlib.sha256()
    for name in sorted(set(names)):
        path = root / name
        if path.is_file():
            fingerprint.update(name.encode() + b'\0' + hashlib.sha256(path.read_bytes()).digest())
    return fingerprint.hexdigest()

primary = source_fingerprint(project_root)
for board in ('sd', 'lite'):
    isolated = source_fingerprint(worktree_root / board / project_root.name)
    if isolated != primary:
        print(f'{board} worktree has different source bytes; using sequential builds.', file=sys.stderr)
        sys.exit(1)
PY
  then
    cleanup_parallel_builds
    build_boards_sequentially
    python3 "$project_root/scripts/check-build-set.py"
    return
  fi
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
    DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=board bash scripts/build.sh sd
  ) > "$project_root/build/verify-superfw-sd-parallel.log" 2>&1 &
  parallel_sd_pid=$!
  (
    cd "$parallel_build_root/lite/superfw"
    DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=board bash scripts/build.sh lite
  ) > "$project_root/build/verify-superfw-lite-parallel.log" 2>&1 &
  parallel_lite_pid=$!

  echo "Building SD and Lite in isolated worktrees while Chis uses the main checkout."
  DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=full bash "$project_root/scripts/build.sh" chis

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
jobs="${DSSMM_SUPERFW_CHECK_JOBS:-3}"
if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
  echo "DSSMM_SUPERFW_CHECK_JOBS must be a positive integer." >&2
  exit 2
fi
logs="$project_root/build/verify-checks"
mkdir -p "$logs"
check_pids=()
check_names=()

finish_check() {
  local pid="${check_pids[0]}" name="${check_names[0]}" status=0
  wait "$pid" || status=$?
  check_pids=("${check_pids[@]:1}")
  check_names=("${check_names[@]:1}")
  cat "$logs/$name.log"
  return "$status"
}

finish_checks() {
  local status=0
  while ((${#check_pids[@]})); do
    finish_check || status=1
  done
  return "$status"
}

queue_check() {
  local name="$1"
  shift
  (
    started=$SECONDS
    status=0
    "$@" || status=$?
    printf '%s: %ds (exit %s)\n' "$name" "$((SECONDS - started))" "$status"
    exit "$status"
  ) > "$logs/$name.log" 2>&1 &
  check_pids+=("$!")
  check_names+=("$name")
  if ((${#check_pids[@]} >= jobs)); then
    if ! finish_check; then
      finish_checks || true
      return 1
    fi
  fi
}

run_ordered_shared_check() {
  local script="$1" runner name
  case "$script" in
    scripts/*.py|tests/*.py) runner=python3 ;;
    scripts/*.sh) runner=bash ;;
    *) echo "Unsupported shared functional test: $script" >&2; return 2 ;;
  esac
  name="${script//\//-}"
  queue_check "shared-${name%.*}" "$runner" "$project_root/$script"
  finish_check
}

while IFS= read -r shared_script; do
  [[ -n "$shared_script" ]] || continue
  if [[ ! -f "$project_root/$shared_script" ]]; then
    echo "Missing shared functional test: $project_root/$shared_script" >&2
    exit 1
  fi
  run_ordered_shared_check "$shared_script"
done < "$(dirname "$project_root")/harnesses/superfw-shared-functional-tests.txt"

queue_check test-build-set python3 "$project_root/tests/test-build-set.py"
queue_check test-plug-bundle python3 "$project_root/tests/test-plug-bundle.py"
queue_check test-theme-settings bash "$project_root/scripts/test-theme-settings.sh"
queue_check test-settings-io bash "$project_root/scripts/test-settings-io.sh"
queue_check test-recents bash "$project_root/scripts/test-recents.sh"
queue_check test-recent-artwork bash "$project_root/scripts/test-recent-artwork.sh"
queue_check test-carousel-source bash "$project_root/scripts/test-carousel-source.sh"
queue_check test-fileutil-boundaries bash "$project_root/scripts/test-fileutil-boundaries.sh"
queue_check test-patchengine-bounds bash "$project_root/scripts/test-patchengine-bounds.sh"
queue_check test-nds-loader bash "$project_root/scripts/test-nds-loader.sh"
queue_check test-loader-layout bash "$project_root/scripts/test-loader-layout.sh"
queue_check test-nor-launch bash "$project_root/scripts/test-nor-launch.sh"
queue_check test-pogo-plugins bash "$project_root/scripts/test-pogo-plugins.sh"
queue_check test-artwork-cart-bus python3 "$project_root/scripts/test-artwork-cart-bus.py"
queue_check test-background-video-bus python3 "$project_root/scripts/test-background-video-bus.py"
queue_check test-carousel-cart-bus python3 "$project_root/scripts/test-carousel-cart-bus.py"
queue_check test-migoomba-bundle python3 "$project_root/scripts/test-migoomba-bundle.py"
queue_check test-plugin-waitcnt-arm python3 "$project_root/scripts/test-plugin-waitcnt-arm.py"
queue_check test-native-emulator-transfer bash "$project_root/scripts/test-native-emulator-transfer.sh"
queue_check test-pogo-adapters python3 "$project_root/scripts/test-pogo-adapters.py"
queue_check test-pogo-reset-arm python3 "$project_root/scripts/test-pogo-reset-arm.py"
queue_check test-pogo-return-arm python3 "$project_root/scripts/test-pogo-return-arm.py"
queue_check test-pogo-boot-arm python3 "$project_root/scripts/test-pogo-boot-arm.py"
queue_check test-icon-resources-arm python3 "$project_root/scripts/test-icon-resources-arm.py"
queue_check test-emulator-recovery bash "$project_root/scripts/test-emulator-recovery.sh"
queue_check test-cartridge-icons bash "$project_root/scripts/test-cartridge-icons.sh"
queue_check test-start-corners bash "$project_root/scripts/test-start-corners.sh"
queue_check test-dssmm-help bash "$project_root/scripts/test-dssmm-help.sh"
queue_check test-memmove32 bash "$project_root/scripts/test-memmove32.sh"
queue_check test-upkr-contract bash "$project_root/scripts/test-upkr-contract.sh"
queue_check test-topbar bash "$project_root/scripts/test-topbar.sh"
queue_check test-settings-highlight bash "$project_root/scripts/test-settings-highlight.sh"
queue_check test-sfx-de bash "$project_root/scripts/test-sfx-de.sh"
queue_check test-update-unlock bash "$project_root/scripts/test-update-unlock.sh"
queue_check test-flash-update bash "$project_root/scripts/test-flash-update.sh"
queue_check test-system-layout bash "$project_root/scripts/test-system-layout.sh"
queue_check test-letter-folder-pack bash "$project_root/scripts/test-letter-folder-pack.sh"
queue_check test-dssmm-font bash "$project_root/scripts/test-dssmm-font.sh"
queue_check test-dssmm-background bash "$project_root/scripts/test-dssmm-background.sh"
queue_check test-dssmm-panel bash "$project_root/scripts/test-dssmm-panel.sh"
queue_check test-preview-pixels python3 "$project_root/tests/test-preview-pixels.py"
queue_check test-launcher-profile bash "$project_root/scripts/test-launcher-profile.sh"
queue_check test-load-feedback bash "$project_root/scripts/test-load-feedback.sh"
queue_check test-progress-panel bash "$project_root/scripts/test-progress-panel.sh"
queue_check test-gbarom-colors bash "$project_root/scripts/test-gbarom-colors.sh"
queue_check test-artwork bash "$project_root/scripts/test-artwork.sh"
queue_check test-list-artwork bash "$project_root/scripts/test-list-artwork.sh"
queue_check test-ingame-selection bash "$project_root/scripts/test-ingame-selection.sh"
queue_check test-ingame-contrast bash "$project_root/scripts/test-ingame-contrast.sh"
queue_check test-browser-motion bash "$project_root/scripts/test-browser-motion.sh"
queue_check test-carousel-cache bash "$project_root/scripts/test-carousel-cache.sh"
queue_check test-fast-carousel-pages bash "$project_root/scripts/test-fast-carousel-pages.sh"
queue_check test-browser-navigation bash "$project_root/scripts/test-browser-navigation.sh"
finish_checks
if [[ "$selected_board" == all ]]; then
  build_boards
else
  DSSMM_SUPERFW_BUILD_JOBS="${DSSMM_SUPERFW_BUILD_JOBS:-2}" DSSMM_BUILD_TESTS=full \
    bash "$project_root/scripts/build.sh" "$selected_board"
  python3 "$project_root/scripts/check-build-set.py" --working-tree "$selected_board"
fi

# Start the longest independent render checks together. Separate each theme's
# work directory, keeping the paired list/empty captures within the same job.
for theme in 6 7; do
  queue_check "recent-carousel-$theme" env -u DSSMM_RECENT_SCENES DSSMM_RECENT_THEMES="$theme" \
    DSSMM_RECENT_OUTPUT="$project_root/build/native-recent-carousel-$theme" \
    bash "$project_root/scripts/test-native-recent-carousel-mgba.sh"
done
queue_check plugin-preview env -u DSSMM_PLUGIN_SYSTEMS bash "$project_root/scripts/test-plugin-preview-mgba.sh"
for theme in 6 7; do
  queue_check "load-popup-$theme" env PREVIEW_OUTPUT="$project_root/build/mgba-popup-$theme" \
    bash "$project_root/scripts/test-load-popup-visuals.sh" "$theme"
done
queue_check native-settings bash "$project_root/scripts/test-native-settings-mgba.sh"
queue_check start-motion bash "$project_root/scripts/test-start-motion-mgba.sh"
queue_check satoru bash "$project_root/scripts/test-satoru-mgba.sh"
if [[ "$selected_board" == all || "$selected_board" == chis ]]; then
  queue_check nor-carousel env DSSMM_PREVIEW_SAVE_CAROUSEL=0 DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash "$project_root/scripts/test-native-nor-carousel-mgba.sh"
  queue_check nor-carousel-save env DSSMM_PREVIEW_SAVE_CAROUSEL=1 DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash "$project_root/scripts/test-native-nor-carousel-mgba.sh"
  queue_check nor-carousel-effects env DSSMM_PREVIEW_SAVE_CAROUSEL=0 DSSMM_CAROUSEL_EFFECTS=1 DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash "$project_root/scripts/test-native-nor-carousel-mgba.sh"
fi
finish_checks

python3 "$project_root/tools/pack-dssmm-resources.py" --check
make -C "$project_root/tests" clean
make -C "$project_root/tests" all
