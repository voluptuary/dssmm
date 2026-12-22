#!/usr/bin/env bash
# Sanitizer mutation fuzzing for the image plugin decoders (no GBA needed).
# Usage: image/tests/run-fuzz.sh [iterations]
set -euo pipefail
cd "$(dirname "$0")/../.."
iterations="${1:-${FUZZ_ITERATIONS:-2000}}"
python3 image/make-test-images.py >/dev/null
mkdir -p work/image-fuzz
# Third-party decoders carry pre-existing UB (picojpeg shifts negative
# values), so they are built with ASan only. First-party sources get
# ASan+UBSan, except the alignment check: structs carved out of img_scratch
# need only 4-byte alignment on the GBA target, while 64-bit hosts report
# their 8-byte struct alignment as UB.
common=(-std=c99 -O1 -g -DIMG_HOST_TEST -fno-omit-frame-pointer -fno-pie -Iimage/plugin)
gcc "${common[@]}" -w -fsanitize=address -c image/plugin/picojpeg.c -o work/image-fuzz/picojpeg.o
gcc "${common[@]}" -w -fsanitize=address -c image/plugin/tjpgd.c -o work/image-fuzz/tjpgd.o
gcc "${common[@]}" -Wall -Wextra -Werror -fsanitize=address,undefined \
  -fno-sanitize=alignment -no-pie \
  image/tests/fuzz_host.c image/plugin/img_reader.c image/plugin/img_view.c \
  image/plugin/img_bmp.c image/plugin/img_gif.c image/plugin/img_png.c \
  image/plugin/img_jpg.c image/plugin/img_dispatch.c \
  work/image-fuzz/picojpeg.o work/image-fuzz/tjpgd.o \
  -o work/image-fuzz/fuzz_host
# shellcheck disable=SC2086
FUZZ_ITERATIONS="$iterations" ./work/image-fuzz/fuzz_host work/image-test/*
