#!/bin/sh
set -eu

project_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_tmp=$(mktemp -d)
trap 'rm -rf "$test_tmp"' EXIT HUP INT TERM

gcc -std=c99 -O2 -Wall -Wextra -Werror \
    -I"$project_root/source" \
    "$project_root/tests/launcher-navigation-host.c" \
    -o "$test_tmp/launcher-navigation-host"
"$test_tmp/launcher-navigation-host"
