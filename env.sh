# Build environment, loaded with "source" by the other scripts. Values you set before are kept.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
case $(uname -s) in
  Darwin) NDK_HOST=darwin-x86_64; _android=$HOME/Library/Android/sdk; _java=/Library/Java/JavaVirtualMachines/temurin-21.jdk/Contents/Home;;
  Linux) NDK_HOST=linux-x86_64; _android=$HOME/android-sdk; _java=/usr/lib/jvm/java-21-openjdk-amd64;;
  *) echo "The ReXGlue SDK builds Android apps on Linux or macOS only. On Windows, use WSL (see README.md)."; exit 1;;
esac
export ROOT NDK_HOST ANDROID_HOME=${ANDROID_HOME:-$_android}
export ANDROID_NDK_HOME=${ANDROID_NDK_HOME:-$ANDROID_HOME/ndk/30.0.16248370} JAVA_HOME=${JAVA_HOME:-$_java}
export PATH=$ANDROID_HOME/cmake/4.1.2/bin:$PATH JOBS=${JOBS:-5}
SDK=$ROOT/sdk; SDK_BUILD=$SDK/out/build/android-arm64; SDK_INSTALL=$SDK/out/install/android-arm64
# run LOGFILE COMMAND... : writes the output to logs/ and shows the errors if the command fails
run() {
  local log=$ROOT/logs/$1.log; shift; mkdir -p "$ROOT/logs"
  "$@" > "$log" 2>&1 || { grep -E "error|FAILED" "$log" | head -20; tail -5 "$log"; echo "Failed, full log: $log"; exit 1; }
}
