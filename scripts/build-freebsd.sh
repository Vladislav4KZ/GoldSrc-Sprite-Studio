#!/bin/sh
set -eu

cmake -B build/freebsd -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++
cmake --build build/freebsd -j"$(sysctl -n hw.ncpu)"
ctest --test-dir build/freebsd --output-on-failure --timeout "${CTEST_TIMEOUT:-60}"
