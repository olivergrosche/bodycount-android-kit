#!/bin/bash
# setup.sh <disc image or default.xex>: gets the SDK, applies the patches, translates the game code and builds the app.
# After an error or an interruption, just run it again.
set -euo pipefail
source "$(dirname "$0")/env.sh"
input=${1:-}; [ -z "$input" ] || input=$(cd "$(dirname "$input")" && pwd)/$(basename "$input")
cd "$ROOT"
XEX_SHA256=0752cb31124ea952b6f44292f2c4a269e58f8c6bdf756c8192d385128b69f295
SDK_COMMIT=62ca06cdb403dcd7c3b87407d8295d6ec90d5e60
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

for tool in git cmake ninja python3; do command -v $tool >/dev/null || { echo "Missing: $tool"; exit 1; }; done
[ -d "$ANDROID_NDK_HOME" ] || { echo "Android NDK not found: $ANDROID_NDK_HOME"; exit 1; }
[ -d "$ANDROID_HOME/platforms/android-35" ] || { echo "Android platform 35 not found in $ANDROID_HOME"; exit 1; }
[ -d "$JAVA_HOME" ] || { echo "Java 21 not found: $JAVA_HOME"; exit 1; }

echo "1/5 Game program"
if [ ! -f app/assets/default.xex ]; then
  [ -f "$input" ] || { echo "Usage: ./setup.sh <disc image or default.xex>"; exit 1; }
  mkdir -p app/assets
  case "$input" in
    *.xex) cp "$input" app/assets/default.xex;;
    *) python3 tools/extract_xex.py "$input" app/assets/default.xex;;
  esac
fi
[ "$(sha256 app/assets/default.xex)" = $XEX_SHA256 ] || { rm app/assets/default.xex; echo "This is a different release of the game. The addresses would not match."; exit 1; }

echo "2/5 ReXGlue SDK 0.16.1"
if [ ! -f sdk/.patched ]; then
  rm -rf sdk
  git clone -q -c advice.detachedHead=false --depth 1 --branch v0.16.1 --recurse-submodules --shallow-submodules https://github.com/rexglue/rexglue-sdk.git sdk
  [ "$(git -C sdk rev-parse HEAD)" = $SDK_COMMIT ] || { echo "The tag v0.16.1 has moved, the patches may not fit."; exit 1; }
  for patch in patches/sdk/*.patch; do git -C sdk apply "$ROOT/$patch"; done
  touch sdk/.patched
fi

echo "3/5 Building the SDK (the longest step)"
cd sdk
run sdk-configure cmake --preset android-arm64 -DANDROID_PLATFORM=android-35 -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_TRACY=OFF
cd "$ROOT"
run sdk-build cmake --build "$SDK_BUILD" --config Release --target all -j "$JOBS"
run sdk-install cmake --install "$SDK_BUILD" --config Release

echo "4/5 Translating the game code"
cd app
run codegen "$SDK_INSTALL/host/bin/rexglue" codegen bodycount_manifest.toml
cd "$ROOT"

echo "5/5 Building the app"
./build.sh
