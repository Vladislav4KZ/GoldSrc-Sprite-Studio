#!/usr/bin/env bash
set -euo pipefail

cmake --preset default
cmake --build --preset default -j"$(nproc)"
ctest --preset default
