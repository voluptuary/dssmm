#!/usr/bin/env bash
# Build and install the pinned upstream mGBA SDL executable used by DSSMM's
# preview/verification fixtures. The Debian 12 mgba-sdl package is 0.10.1, and
# upstream 0.11.0 .debs target newer glibc/FFmpeg, so build the verified tag.
set -euo pipefail

version="0.11.0"
sha256="0aa766c19087ae34ad23d85889e540c80a459f9de49ea1b76efee160bbb7aadf"
url="https://github.com/mgba-emu/mgba/archive/refs/tags/${version}.tar.gz"
prefix="/opt/mgba-${version}"
binary="/usr/games/mgba"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

curl -fsSL --retry 3 "$url" -o "$work/mgba.tar.gz"
echo "${sha256}  $work/mgba.tar.gz" | sha256sum -c -
tar -xzf "$work/mgba.tar.gz" -C "$work"

cmake -S "$work/mgba-${version}" -B "$work/build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBUILD_SDL=ON -DBUILD_QT=OFF -DBUILD_SHARED=ON -DBUILD_LTO=ON \
    -DM_CORE_GBA=ON -DM_CORE_GB=ON \
    -DUSE_FFMPEG=OFF -DUSE_LIBZIP=OFF -DUSE_SQLITE3=OFF -DUSE_LUA=OFF \
    -DUSE_EDITLINE=OFF -DUSE_ELF=OFF -DUSE_JSON_C=OFF -DUSE_DISCORD_RPC=OFF \
    -DUSE_FREETYPE=OFF -DUSE_PNG=ON -DUSE_ZLIB=ON -DUSE_MINIZIP=ON
cmake --build "$work/build" --parallel "$(nproc)"
rm -rf "$prefix"
cmake --install "$work/build"
install -d /usr/games
ln -sfn "$prefix/bin/mgba" "$binary"

reported="$("$binary" --version)"
echo "$reported"
case "$reported" in
    *" ${version} "*) ;;
    *)
        echo "unexpected mGBA version (expected ${version}): $reported" >&2
        exit 1
        ;;
esac
