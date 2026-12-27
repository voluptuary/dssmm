#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(dirname "$script_dir")"
repo_dir="$(dirname "$project_dir")"
common_list="$repo_dir/harnesses/air-shared-functional-tests.txt"
test_scripts=()
common_scripts=()
while IFS= read -r name; do
    [[ -n "$name" ]] || continue
    script="$script_dir/$name"
    if [[ ! -f "$script" ]]; then
        printf 'Missing shared functional test: %s\n' "$script" >&2
        exit 1
    fi
    common_scripts+=("$script")
done < "$common_list"
test_scripts=("${common_scripts[@]}")
shopt -s nullglob
for script in "$script_dir"/test-*.sh; do
    common=0
    for shared in "${common_scripts[@]}"; do
        if [[ "$script" == "$shared" ]]; then
            common=1
            break
        fi
    done
    (( common )) || test_scripts+=("$script")
done

if (( ${#test_scripts[@]} == 0 )); then
	printf 'No host test scripts found in %s\n' "$script_dir" >&2
	exit 1
fi

start_time=$SECONDS
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT
background_scripts=()
background_pids=()
status=0

# These fixtures own separate temporary/output directories and can overlap
# the small host checks. Keep each fixture transcript and exit status intact.
for test_script in "${test_scripts[@]}"; do
    case "${test_script##*/}" in
        test-air-sd-mgba.sh)
            bash "$test_script" >"$logs/${test_script##*/}" 2>&1 &
            background_pids+=("$!")
            background_scripts+=("$test_script")
            ;;
    esac
done

for test_script in "${test_scripts[@]}"; do
    case "${test_script##*/}" in
        test-air-sd-mgba.sh) continue ;;
    esac
    printf '\n[%ds elapsed] %s\n' "$((SECONDS - start_time))" "${test_script##*/}"
    bash "$test_script" || status=1
done

for index in "${!background_pids[@]}"; do
    name="${background_scripts[$index]##*/}"
    printf '\n[%ds elapsed] %s\n' "$((SECONDS - start_time))" "$name"
    wait "${background_pids[$index]}" || status=1
    cat "$logs/$name"
done

if ((status)); then
    exit "$status"
fi
printf '\nAll %d host test scripts passed in %ds.\n' "${#test_scripts[@]}" "$((SECONDS - start_time))"
