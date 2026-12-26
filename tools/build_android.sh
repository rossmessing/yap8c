#!/bin/bash
# Builds the core for Android phones and tablets. Needs Google's NDK (ANDROID_NDK_HOME, or Homebrew's
# android-ndk). Output: build/android/ABI/yap8c_libretro_android.so, for arm64-v8a unless ABIs are named.
# tools/build_android.sh [arm64-v8a|armeabi-v7a|x86_64]...
set -eu
cd "$(dirname "$0")/.."
NDK=${ANDROID_NDK_HOME:-/opt/homebrew/share/android-ndk}
[ -f "$NDK/build/cmake/android.toolchain.cmake" ] || { echo "No Android NDK in $NDK. Set ANDROID_NDK_HOME."; exit 1; }
[ $# -gt 0 ] || set -- arm64-v8a
for abi in "$@"; do
    out=build/android/$abi; mkdir -p "$out"
    # The C++ library goes inside the core. 16 KB pages are what newer Android versions ask for.
    cmake -S . -B "$out/obj" -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$abi" \
        -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_SHARED_LINKER_FLAGS="-s -Wl,-z,max-page-size=16384" -DCMAKE_MODULE_LINKER_FLAGS="-s -Wl,-z,max-page-size=16384" > "$out.log"
    cmake --build "$out/obj" -j6 --target yap8c_libretro yap8c_state_test yap8c_bench yap8c_run yap8c_host >> "$out.log"
    cp "$out/obj/yap8c_libretro.so" "$out/yap8c_libretro_android.so"
    ls -la "$out/yap8c_libretro_android.so"
done
