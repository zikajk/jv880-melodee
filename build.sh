#!/usr/bin/env bash
# Build from a clean checkout. Only the ARM64 target is for the MPC Sample.
set -euo pipefail
cd "$(dirname "$0")"
python3 tools/sdk/gen_sdk_params.py
python3 tools/split_glass.py
flags=(-std=c++17 -O2 -pthread -Isrc -Iframework -ffunction-sections -fdata-sections -fvisibility=hidden -fvisibility-inlines-hidden -ffile-prefix-map="$PWD"=.)
link=(-shared -fPIC -Wl,--version-script=exports.map -Wl,--gc-sections -Wl,-s -Wl,-z,defs)
case ${1:-native} in
  native)
    for suite in panel storage; do
      "${CXX:-g++}" "${flags[@]}" "tests/${suite}_test.cpp" -o "build/${suite}_test"
      "build/${suite}_test"
    done
    "${CXX:-g++}" "${flags[@]}" tests/engine_test.cpp src/engine_mcu*.cpp src/engine_pcm.cpp src/engine_resample.cpp -o build/engine_test
    build/engine_test
    "${CXX:-g++}" "${flags[@]}" "${link[@]}" src/*.cpp -o build/jv880-native.so
    "${CXX:-g++}" "${flags[@]}" tests/host_test.cpp -ldl -o build/host_test
    build/host_test
    ;;
  arm64)
    # Keep the Nix cross-linker from embedding build-machine library paths.
    export NIX_DONT_SET_RPATH_aarch64_unknown_linux_gnu=1
    lib=build/jv880-arm64.so
    "${ARM64_CXX:-aarch64-linux-gnu-g++}" "${flags[@]}" "${link[@]}" -mcpu=cortex-a55 src/*.cpp -o "$lib"
    if readelf -d "$lib" | grep -E 'RPATH|RUNPATH'; then
      "${ARM64_PATCHELF:-patchelf}" --remove-rpath "$lib"
    fi
    ;;
  *) echo 'Usage: bash build.sh [native|arm64]' >&2; exit 2 ;;
esac
