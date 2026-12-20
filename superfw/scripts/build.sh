#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
board="${1:-sd}"
case "$board" in
  sd|lite|chis) ;;
  *) echo "Unknown SuperFW board '$board' (choose sd, lite, or chis)." >&2; exit 2 ;;
esac
cd "$project_root"
started=$SECONDS
# DSSMM_BUILD_NUMBER may be set by a caller rebuilding a published
# asset in place at its original build number (release corrections);
# otherwise the number derives from the full git history.
build_number="${DSSMM_BUILD_NUMBER:-$(git rev-list --count HEAD)}"
if [[ ! "$build_number" =~ ^[0-9]+$ ]]; then
  echo "DSSMM_BUILD_NUMBER must be a positive integer." >&2
  exit 2
fi
# A build-only caller still packages the image and checks its size below.
# The verifier uses "board" for SD/Lite and "full" for Chis.
test_mode="${DSSMM_BUILD_TESTS:-full}"
case "$test_mode" in
  full|board|none) ;;
  *) echo "Unknown DSSMM_BUILD_TESTS='$test_mode' (choose full, board or none)" >&2; exit 2 ;;
esac
make clean
jobs="${DSSMM_SUPERFW_BUILD_JOBS:-1}"
if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
  echo "DSSMM_SUPERFW_BUILD_JOBS must be a positive integer." >&2
  exit 2
fi
make -j"$jobs" DSSMM_BUILD_NUMBER="$build_number" BOARD="$board"
if [[ "$test_mode" != none ]]; then
  python3 scripts/test-boot-resources-arm.py
  python3 scripts/check-carousel-memory.py firmware.ewram.elf
  python3 scripts/test-native-settings-arm.py
  python3 scripts/test-native-plugins-arm.py
  python3 scripts/test-native-plugins-arm.py --native-gbc
  python3 scripts/test-native-plugins-arm.py --native-image
  # Mid-load card read error: no launch, then the same load must recover clean.
  python3 scripts/test-native-plugins-arm.py --extension sms --fault-read-after 10 --recover
  python3 scripts/test-menu-sfx-arm.py
  python3 scripts/check-ingame-package.py
fi
if [[ "$test_mode" == full ]]; then
  python3 scripts/test-artwork-compositor-arm.py
  if [[ "$board" == chis ]]; then
    python3 scripts/test-native-plugins-arm.py --native-s8gba
  fi
fi
if [[ "$test_mode" != none && "${DSSMM_ARM_IGM:-0}" == 1 ]]; then
  python3 scripts/check-ingame-package.py --arm
fi
mkdir -p "build/$board"
python3 - "$board" "$build_number" <<'PY'
import hashlib,json,pathlib,subprocess,sys
board,number=sys.argv[1:]
sys.path.insert(0,str(pathlib.Path('scripts').resolve()))
from firmware_limits import check_image
def git(*args): return subprocess.check_output(['git',*args],text=True).strip()
image=pathlib.Path('build')/board/'superfw.fw'
image_bytes=pathlib.Path('superfw.gba').read_bytes()
sizes=check_image(board,image_bytes)
fingerprint=hashlib.sha256()
for name in sorted(set(git('ls-files','--cached','--others','--exclude-standard','.').splitlines())):
    path=pathlib.Path(name)
    if path.is_file():
        fingerprint.update(name.encode()+b'\0'+hashlib.sha256(path.read_bytes()).digest())
record={'source_tree_sha256':fingerprint.hexdigest(),'board':board,'dssmm_build':int(number),'source_commit':git('rev-parse','HEAD'),
        'source_dirty':bool(git('status','--porcelain','--untracked-files=normal','--','.')),
        'firmware_sha256':hashlib.sha256(image_bytes).hexdigest(),
        'validation':'built; runtime and hardware validation not implied'}
record.update(sizes)
pending_image=image.with_suffix('.fw.tmp')
pending_record=image.parent/'build-info.json.tmp'
pending_image.write_bytes(image_bytes)
pending_record.write_text(json.dumps(record,indent=2)+'\n')
pending_image.replace(image)
pending_record.replace(image.parent/'build-info.json')
print(f"DSSMM Build {number} ({board}); source {record['source_commit']}; dirty={record['source_dirty']}")
PY
printf 'Built %s (%ss including board checks)\n' "$project_root/build/$board/superfw.fw" "$((SECONDS - started))"
