#!/bin/bash
# run.sh thread-linux: builds the thread test and runs it on this computer (Linux only).
# run.sh thread | gpu [--build-only]: builds a test and runs it on the connected device (adb), without the game.
# With several devices, set ANDROID_SERIAL.
set -euo pipefail
source "$(dirname "$0")/../env.sh"; cd "$ROOT"
out=tests/out; dir=/data/local/tmp/bodycount-test; mkdir -p $out
bin=$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/$NDK_HOST; cxx=("$bin/bin/clang++" --target=aarch64-linux-android35 -std=c++23 -O2)
case ${1:-} in
  thread-linux)
    lib=$(dirname "$(find "$SDK"/out/linux-*/Release -name librexbase.so | head -1)")
    clang++ -std=c++23 -O2 -I"$SDK_INSTALL/include" -Isdk/include tests/thread_start.cpp sdk/cmake/rexglue_host_alloc_stub.cpp \
      -L"$lib" -lrexbase -Wl,-rpath,"$lib" -Wl,--allow-shlib-undefined -o $out/test-linux
    exec $out/test-linux;;
  thread)
    "${cxx[@]}" -I"$SDK_INSTALL/include" -Isdk/include tests/thread_start.cpp sdk/cmake/rexglue_host_alloc_stub.cpp \
      -L"$SDK_INSTALL/lib" -L"$SDK/out/android-arm64/Release" -lrexbase -Wl,--allow-shlib-undefined -o $out/test
    files=($out/test "$SDK/out/android-arm64/Release/librexbase.so" "$bin/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so");;
  gpu)
    "${cxx[@]}" -static-libstdc++ -march=armv8.2-a+fp16 -I"$SDK_BUILD/generated/gpu/xenos/shaders/vulkan_spirv" -Isdk/include \
      tests/gpu_half.cpp -lvulkan -o $out/test
    files=($out/test);;
  *) echo "Usage: tests/run.sh thread-linux | thread | gpu [--build-only]"; exit 1;;
esac
[ "${2:-}" != --build-only ] || { echo "Built: $out/test"; exit; }
adb shell mkdir -p $dir; adb push "${files[@]}" $dir >/dev/null
adb shell "cd $dir && chmod 755 test && LD_LIBRARY_PATH=. ./test"; adb shell rm -r $dir
