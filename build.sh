#!/bin/bash
# Builds the app after a change in app/. After a change in sdk/, call it as: build.sh sdk
set -euo pipefail
source "$(dirname "$0")/env.sh"; cd "$ROOT"
if [ "${1:-}" = sdk ]; then
  run sdk-build cmake --build "$SDK_BUILD" --config Release --target all -j "$JOBS"
  run sdk-install cmake --install "$SDK_BUILD" --config Release
fi
run app-configure cmake -S app -B app/out -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-35 -DANDROID_STL=c++_shared -Drexglue_DIR="$SDK_INSTALL/lib/cmake/rexglue"
run app-build cmake --build app/out --target bodycount_android -j "$JOBS"
echo "Done: $(find app/out -name bodycount_android.apk)"
