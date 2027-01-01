#!/bin/sh
# Fetches melonDS, runs the test program, then builds the library for Android into $1.
set -e
cd "$(dirname "$0")"
TAG=1.1
COMMIT=b86390e4428bf38ce4c1ce0e9ca446d6d25955e8
if [ ! -d .melonds ]; then
  git clone -q --depth 1 -b $TAG https://github.com/melonDS-emu/melonDS.git .melonds
  [ "$(git -C .melonds rev-parse HEAD)" = $COMMIT ] || { echo "melonDS $TAG is not the one we know"; exit 1; }
fi
sh tests/run.sh
[ -n "$1" ] || exit 0
cmake -S . -B out/arm64 -DCMAKE_BUILD_TYPE=Release -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_static \
  -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake"
cmake --build out/arm64 --target alizeds -j"$(nproc)"
BIN=$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin
mkdir -p "$1/arm64-v8a"
"$BIN/llvm-strip" -o "$1/arm64-v8a/libalizeds.so" out/arm64/libalizeds.so
"$BIN/llvm-readelf" -d --dyn-syms "$1/arm64-v8a/libalizeds.so" | grep -E 'NEEDED|DsCore_open'
"$BIN/llvm-readelf" -lW "$1/arm64-v8a/libalizeds.so" | grep LOAD
ls -la "$1/arm64-v8a"
