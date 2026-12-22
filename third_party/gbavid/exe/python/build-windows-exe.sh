#!/usr/bin/env bash
# Build the single-file Windows AGV-Encoder.exe via PyInstaller running
# under Wine (CPython 3.12 in the Wine prefix). No Electron, no installer:
# the result is ONE self-contained exe (Python + Tkinter GUI + NumPy +
# bundled encoder + static ffmpeg.exe inside it).
#
# Requires: wine64 (and wine32 not needed), network on FIRST run only
# (to install Python/PyInstaller/NumPy into the Wine prefix and fetch
# ffmpeg.exe if not already present). The produced exe runs offline.
set -euo pipefail
cd "$(dirname "$0")"

export WINEPREFIX="${WINEPREFIX:-$HOME/.wine-wow}"
export WINEDEBUG="${WINEDEBUG:--all}"

PYEXE="$WINEPREFIX/drive_c/users/user/AppData/Local/Programs/Python/Python312/python.exe"
if [ ! -f "$PYEXE" ]; then
  echo "Windows Python 3.12 not found in $WINEPREFIX — downloading installer..."
  curl -fL "https://www.python.org/ftp/python/3.12.10/python-3.12.10-amd64.exe" -o /tmp/py312-installer.exe
  timeout 600 xvfb-run -a wine /tmp/py312-installer.exe /quiet InstallAllUsers=0 \
    PrependPath=0 Include_test=0 Include_launcher=0 Shortcuts=0
fi
test -f "$PYEXE"

echo "Ensuring PyInstaller + NumPy in the Wine Python..."
timeout 900 xvfb-run -a wine "$PYEXE" -c "import PyInstaller, numpy" 2>/dev/null \
  || timeout 1200 xvfb-run -a wine "$PYEXE" -m pip install --quiet pyinstaller "numpy==1.26.4"

# Stage the build tree (fresh encoder copy every run: single source of truth).
rm -rf build dist
mkdir -p build
cp gui.py build/gui.py
cp ../../converter/agv_batch_encode.py build/agv_encoder.py

if [ -f resources/encoder/ffmpeg.exe ]; then
  cp resources/encoder/ffmpeg.exe build/ffmpeg.exe
  cp resources/encoder/FFMPEG-LICENSE.txt build/FFMPEG-LICENSE.txt 2>/dev/null || true
elif [ -f ../../converter/ffmpeg.exe ]; then
  cp ../../converter/ffmpeg.exe build/ffmpeg.exe
else
  echo "Downloading static FFmpeg (essentials)..."
  curl -fL "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip" -o /tmp/ffmpeg.zip
  rm -rf /tmp/ffx && mkdir -p /tmp/ffx
  unzip -oq /tmp/ffmpeg.zip -d /tmp/ffx
  cp /tmp/ffx/ffmpeg-*/bin/ffmpeg.exe build/ffmpeg.exe
  cp /tmp/ffx/ffmpeg-*/LICENSE.txt build/FFMPEG-LICENSE.txt 2>/dev/null || true
fi

ADD_DATA="FFMPEG-LICENSE.txt;."
[ -f build/FFMPEG-LICENSE.txt ] || ADD_DATA=""

echo "Running PyInstaller (onefile, windowed)..."
cd build
timeout 1800 xvfb-run -a wine "$PYEXE" -m PyInstaller --noconfirm --clean \
  --onefile --windowed --name AGV-Encoder \
  --distpath . --workpath work --specpath . \
  --add-binary "ffmpeg.exe;." \
  ${ADD_DATA:+--add-data "$ADD_DATA"} \
  --hidden-import agv_encoder --hidden-import numpy \
  gui.py
cd ..

test -f build/AGV-Encoder.exe
cp build/AGV-Encoder.exe AGV-Encoder.exe
rm -rf dist
echo "Built:"
ls -lh AGV-Encoder.exe
file AGV-Encoder.exe
