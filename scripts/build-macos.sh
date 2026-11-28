#!/usr/bin/env bash
set -euo pipefail

QT_PREFIX="${QT_PREFIX:-$(brew --prefix qt@6 2>/dev/null || true)}"
CMAKE_ARGS=()
if [[ -n "$QT_PREFIX" ]]; then
  CMAKE_ARGS+=("-DCMAKE_PREFIX_PATH=$QT_PREFIX")
fi

cmake -B build/macos -G Ninja -DCMAKE_BUILD_TYPE=Release "${CMAKE_ARGS[@]}"
cmake --build build/macos -j"$(sysctl -n hw.ncpu)"
ctest --test-dir build/macos --output-on-failure
