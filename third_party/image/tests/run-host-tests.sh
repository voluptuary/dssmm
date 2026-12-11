#!/usr/bin/env bash
# Host tests for the image plugin decoders + view mapper (no GBA needed).
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 image/make-test-images.py
mkdir -p work/image-test
# Vendored picojpeg.c builds without -Werror (upstream warnings are
# benign there); first-party decoder sources stay -Werror-clean.
gcc -std=c99 -O1 -DIMG_HOST_TEST -Iimage/plugin \
  -c image/plugin/picojpeg.c -o work/image-test/picojpeg.o
gcc -std=c99 -Wall -Wextra -Werror -O1 -DIMG_HOST_TEST -Iimage/plugin \
  image/tests/host_test.c image/plugin/img_reader.c image/plugin/img_view.c \
  image/plugin/img_bmp.c image/plugin/img_gif.c image/plugin/img_png.c \
  image/plugin/img_jpg.c image/plugin/img_dispatch.c image/plugin/tjpgd.c \
  work/image-test/picojpeg.o \
  -o work/image-test/host_test
./work/image-test/host_test
