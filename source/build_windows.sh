#!/bin/bash
# Builds "Wild Riders Arcade 4K.exe" on Linux or WSL (Ubuntu 24.04).
#   sudo apt install git cmake ninja-build mingw-w64
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${1:-$HERE/build}
FLYCAST=b515623c6a88a10b76417891119cbe5c02faee23

if [ ! -d "$WORK/flycast" ]; then
	mkdir -p "$WORK"
	git clone https://github.com/flyinghead/flycast "$WORK/flycast"
	cd "$WORK/flycast"
	git checkout -q $FLYCAST
	git submodule update --init --recursive
	git apply --binary "$HERE/flycast-changes.patch"
	cp -r "$HERE/files/." .
fi
cd "$WORK/flycast"
cmake -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$HERE/mingw.cmake" \
	-DCMAKE_C_FLAGS="-I$HERE/winshim" -DCMAKE_CXX_FLAGS="-I$HERE/winshim" \
	-DUSE_HOST_LIBZIP=OFF -DUSE_HOST_SDL=OFF -DUSE_BREAKPAD=OFF -DUSE_DISCORD=OFF -DUSE_LUA=OFF \
	-DUSE_LIBAO=OFF -DUSE_ALSA=OFF -DUSE_PULSEAUDIO=OFF
cmake --build build-win
cp "build-win/Wild Riders Arcade 4K.exe" "$WORK/"
echo "Done: $WORK/Wild Riders Arcade 4K.exe"
