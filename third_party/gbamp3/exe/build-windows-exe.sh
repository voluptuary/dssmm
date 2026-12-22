#!/usr/bin/env bash
# Build the single-file Windows "GBAmp3 Re-encoder.exe" natively in C
# (Win32 GUI, MinGW-w64). The exe embeds a static FFmpeg build
# (zlib-compressed resource, inflated to "<output>\.gbamp3-ffmpeg.exe"
# at batch time), so the shipped file needs nothing else: no Python,
# no FFmpeg install, no companion files. Runs fully offline.
#
# Host requirements (Ubuntu 24.04):
#   sudo apt install gcc-mingw-w64-x86-64 libz-mingw-w64-dev
# FFmpeg source (first build only, needs network):
#   exe/resources/ffmpeg.exe if present, else the Gyan essentials zip
#   is downloaded into exe/build/ and cached there.
set -euo pipefail
cd "$(dirname "$0")"

CC="${CC:-x86_64-w64-mingw32-gcc}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"
command -v "$CC" >/dev/null || {
  echo "error: $CC not found. Install: sudo apt install gcc-mingw-w64-x86-64 libz-mingw-w64-dev" >&2
  exit 1
}
command -v "$WINDRES" >/dev/null || {
  echo "error: $WINDRES not found (same mingw-w64 package)." >&2
  exit 1
}
ls /usr/x86_64-w64-mingw32/lib/libz.a >/dev/null 2>&1 || {
  echo "error: static zlib (libz.a) not found. Install: sudo apt install libz-mingw-w64-dev" >&2
  exit 1
}

mkdir -p build
FFMPEG_EXE=""
if [ -f resources/ffmpeg.exe ]; then
  FFMPEG_EXE="resources/ffmpeg.exe"
elif [ ! -f build/ffmpeg-essentials.zip ]; then
  echo "Downloading static FFmpeg (Gyan essentials)..."
  curl -fL "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" \
    -o build/ffmpeg-essentials.zip
fi
if [ -z "$FFMPEG_EXE" ]; then
  rm -rf build/ffx && mkdir -p build/ffx
  python3 -c "import zipfile; zipfile.ZipFile('build/ffmpeg-essentials.zip').extractall('build/ffx')"
  FFMPEG_EXE="$(find build/ffx -name ffmpeg.exe | head -1)"
  [ -n "$FFMPEG_EXE" ] || { echo "error: ffmpeg.exe not found in essentials zip" >&2; exit 1; }
  LIC="$(find build/ffx -maxdepth 2 -name LICENSE | head -1)"
  [ -n "$LIC" ] && cp "$LIC" FFMPEG-LICENSE.txt
fi
echo "ffmpeg: $FFMPEG_EXE ($(stat -c%s "$FFMPEG_EXE") bytes)"

echo "Compressing ffmpeg resource (zlib level 9)..."
python3 - "$FFMPEG_EXE" <<'PYEOF'
import sys, zlib
data = open(sys.argv[1], 'rb').read()
blob = len(data).to_bytes(8, 'little') + zlib.compress(data, 9)
open('ffmpeg.dat', 'wb').write(blob)
print(f"ffmpeg.dat: {len(blob)} bytes (raw {len(data)})")
PYEOF

echo "Compiling resources..."
"$WINDRES" gbamp3_reencoder.rc -O coff -o build/res.o

echo "Linking GBAmp3 Re-encoder.exe..."
"$CC" -O2 -Wall -Wextra -mwindows -municode -static-libgcc \
  -o "GBAmp3 Re-encoder.exe" gbamp3_reencoder.c build/res.o \
  -Wl,-Bstatic -lz -Wl,-Bdynamic -lcomctl32 -lshell32 -lole32

echo "Built: GBAmp3 Re-encoder.exe ($(stat -c%s 'GBAmp3 Re-encoder.exe') bytes)"
echo "Smoke test (headless):  wine 'GBAmp3 Re-encoder.exe' --mp3-encode <folder> <out> 16000 64k 0 0"
echo "GUI self-test:          wine 'GBAmp3 Re-encoder.exe' --selftest result.txt <folder>"
