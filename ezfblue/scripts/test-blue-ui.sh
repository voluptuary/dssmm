#!/usr/bin/env bash
# Run shared software/UI tests against BLUE's actual sources, never the retained donor.
set -euo pipefail
repo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
test_root="$(mktemp -d)"
trap 'rm -rf "$test_root"' EXIT
stage_root="$test_root/ezfblue"
mkdir -p "$stage_root/source" "$stage_root/scripts"
# Real copies are essential: filesystem tests instrument their private ff15 tree.
cp -R "$repo_dir/targets/blue/source/." "$stage_root/source/"
cp "$stage_root/source/ezbluekernel.c" "$stage_root/source/ezkernelnew.c"
# Fixture-relative ../source includes must also resolve to the private BLUE source.
cp -R "$repo_dir/tests" "$stage_root/tests"
# Shared test scripts also call sibling helpers in scripts/ (e.g.
# generators); stage the whole directory, not just the test entry.
cp -R "$repo_dir/scripts/." "$stage_root/scripts/"
# A few shared scripts reference the real BLUE layout directly
# (targets/blue/source/...); mirror it inside the staging root.
mkdir -p "$stage_root/targets/blue"
ln -s ../../source "$stage_root/targets/blue/source"
cp "$repo_dir/targets/blue/Makefile" "$stage_root/targets/blue/Makefile"
for item in docs files images; do
    ln -s "$repo_dir/$item" "$stage_root/$item"
done
ln -s "$repo_dir/../third_party" "$test_root/third_party"
export GIT_DIR="$(git -C "$repo_dir" rev-parse --absolute-git-dir)"
export GIT_WORK_TREE="$(git -C "$repo_dir" rev-parse --show-toplevel)"
tests=()
while IFS= read -r script; do
    [[ -n "$script" ]] || continue
    test="${script#test-}"
    tests+=("${test%.sh}")
done < "$repo_dir/../harnesses/ez-shared-functional-tests.txt"
# BLUE's NOR extensions and the DE/BLUE save-popup check follow the core.
tests+=(nor-thumbnail-fallback-host nor-write-result-host save-popup-artwork-host)
# Optional focused checks retain the complete list as the default verifier.
if (( $# )); then
    for requested in "$@"; do
        case " ${tests[*]} " in
            *" $requested "*) ;;
            *) echo "Unknown BLUE software suite: $requested" >&2; exit 2 ;;
        esac
    done
    tests=("$@")
fi
for test in "${tests[@]}"; do
    cp "$repo_dir/scripts/test-$test.sh" "$stage_root/scripts/"
    if [[ "$test" == cheat-state-host ]]; then
        sed -i 's@tests/cheat-state-host.c@tests/blue-cheat-state-host.c@' "$stage_root/scripts/test-$test.sh"
    fi
    if [[ "$test" == savefile-host ]]; then
        # RAM placement changed; extraction still tests the same production function.
        sed -i 's/\^u32 IWRAM_CODE Save_savefile/\^u32 (IWRAM_CODE )?Save_savefile/' "$stage_root/scripts/test-$test.sh"
    fi
    native_fixture=0
    if [[ "$test" == native-launch-mgba || "$test" == native-menu-preview-mgba ]]; then
        # The native builders compile ezbluekernel.c plus their fixture C file;
        # the DE-layout alias would otherwise compile the full kernel twice.
        rm "$stage_root/source/ezkernelnew.c"
        native_fixture=1
    fi
    echo "BLUE software suite: $test"
    bash "$stage_root/scripts/test-$test.sh"
    if (( native_fixture )); then
        cp "$stage_root/source/ezbluekernel.c" "$stage_root/source/ezkernelnew.c"
    fi
done
echo "All ${#tests[@]} BLUE software/UI suites passed against targets/blue/source."
