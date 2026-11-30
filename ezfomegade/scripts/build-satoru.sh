#!/usr/bin/env bash
set -euo pipefail

variant=$1
output=$(realpath -m "$2")
patch="$(cd -- "$(dirname -- "$0")" && pwd)/satoru-dssmm.patch"
revision=5dc935226636a009af70a1350a05e32f67a52cfe
work=$(mktemp -d "$(dirname "$output")/satoru.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

git -C "$work" init -q
git -C "$work" fetch -q --depth=1 https://github.com/Excalica/Satoru.git "$revision"
git -C "$work" -c core.autocrlf=false checkout -q --detach "$revision"
git -C "$work" apply --ignore-space-change --unidiff-zero "$patch"

# The enclosing kernel's recursive make flags do not apply to Satoru.
env -u MAKEFLAGS -u MFLAGS make -C "$work" --no-print-directory \
    VARIANT="$variant" LIBGBA="${LIBGBA:-$DEVKITPRO/libgba}"
name="satoru${variant:+_$variant}"
cp "$work/$name.elf" "${output%.gba}.elf"
mv "$work/$name.gba" "$output"
