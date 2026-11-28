#!/usr/bin/env bash
# Compila y prueba Tuna GX en la PC (WSL, x86): flujo GX -> cuadro grabado.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cmake -S "$ROOT" -B "$ROOT/build-x86" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++
cmake --build "$ROOT/build-x86"
ctest --test-dir "$ROOT/build-x86" --output-on-failure
