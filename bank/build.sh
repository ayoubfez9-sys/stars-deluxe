#!/bin/sh
# Fetches PKHeX, runs the tests, then builds the library for Android into $1.
set -e
cd "$(dirname "$0")"
TAG=26.12.02
COMMIT=2a98ea6c4effad00c8db8100ebc4505e0fa2ae34
if [ ! -d .pkhex ]; then
  git clone -q --depth 1 -b $TAG https://github.com/kwsch/PKHeX.git .pkhex
  [ "$(git -C .pkhex rev-parse HEAD)" = $COMMIT ] || { echo "PKHeX $TAG is not the one we know"; exit 1; }
  cp shims/*.cs .pkhex/PKHeX.Core/
fi
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
dotnet run --project tests -c Release -- system
[ -n "$1" ] || exit 0
NDK_BIN=$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin
export PATH=$NDK_BIN:$PATH
publish() { # project, processor, clang
  dotnet publish "$1" -c Release -r "linux-bionic-$2" -p:ForAndroid=true -p:DisableUnsupportedError=true \
    -p:PublishAotUsingRuntimePack=true -p:CppCompilerAndLinker="$3" -p:ObjCopyName=llvm-objcopy -o "$4"
}
publish engine arm64 aarch64-linux-android29-clang out/arm64
mkdir -p "$1/arm64-v8a"
cp out/arm64/alizebank.so "$1/arm64-v8a/libalizebank.so"
llvm-readelf -d --dyn-syms "$1/arm64-v8a/libalizebank.so" | grep -E 'NEEDED|alize_bank'
llvm-readelf -lW "$1/arm64-v8a/libalizebank.so" | grep LOAD
ls -la "$1/arm64-v8a"
[ -z "$2" ] || publish tests x64 x86_64-linux-android29-clang "$2"
