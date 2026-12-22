#!/usr/bin/env bash
# Build the single-file Windows AGV-Encoder.exe natively in C
# (Win32 GUI + ported encoder core, MinGW-w64). The exe embeds a
# static FFmpeg build (zlib-compressed resource, inflated to
# "<output folder>\.agv-ffmpeg.exe" at batch time) and the 64 KiB
# GBA player stub used for .gba output, so the shipped file needs
# nothing else: no Python, no FFmpeg install, no companion files.
# Runs fully offline after the first build.
#
# Host requirements (Ubuntu 24.04):
#   sudo apt install gcc-mingw-w64-x86-64 libz-mingw-w64-dev python3-pil
# FFmpeg source (first build only, needs network):
#   downloads/caches the Gyan essentials zip into build/ on first run
#   (same source as the GBAmp3 Re-encoder build).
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
open('build/ffmpeg.dat', 'wb').write(blob)
print(f"ffmpeg.dat: {len(blob)} bytes (raw {len(data)})")
PYEOF

echo "Extracting GBA player stub from the Python encoder source..."
python3 - <<'PYEOF'
import base64, re, zlib
src = open('../../converter/agv_batch_encode.py').read()
m = re.search(r'STUB_ZLIB_B64 = "([^"]+)"', src)
assert m, "STUB_ZLIB_B64 not found"
raw = zlib.decompress(base64.b64decode(m.group(1)))
open('build/player_stub.bin', 'wb').write(raw)
print(f"player_stub.bin: {len(raw)} bytes")
PYEOF

echo "Generating icon..."
python3 make-icon.py app.ico

echo "Compiling resources..."
"$WINDRES" agv_encoder.rc -O coff -o build/res.o

echo "Linking AGV-Encoder.exe..."
"$CC" -O2 -Wall -Wextra -mwindows -municode -static-libgcc \
  -o "AGV-Encoder.exe" agv_encoder.c agvcore.c agvkern.c agvtext.c build/res.o \
  -Wl,-Bstatic -lz -Wl,-Bdynamic -lcomctl32 -lshell32 -lole32

echo "Built: AGV-Encoder.exe ($(stat -c%s 'AGV-Encoder.exe') bytes)"
echo "Headless smoke test:  wine 'AGV-Encoder.exe' --agv-encode <folder> --out-dir <out>"
echo "GUI self-test:        wine 'AGV-Encoder.exe' --selftest result.txt <folder> [shot.bmp]"
