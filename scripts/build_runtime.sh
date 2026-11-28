#!/usr/bin/env bash
# Compila el runtime de WiiCompiled con Tuna GX (sin Aurora ni Dawn) en la PC.
#
#   bash scripts/build_runtime.sh            # con tu juego traducido si existe
#                                            # (generated/build_shards): sale WiiCompiled
#   TUNA_AUDIT=1 bash scripts/build_runtime.sh   # solo el runtime, sin juego
#
# Variables: BUILD_DIR, JOBS, TUNA_GLES_INCLUDE_DIR (encabezados de Khronos
# sueltos si el sistema no los trae).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WS="$ROOT/third_party/wiicompiled-tuna"
[ -f "$WS/runtime/cmake/TunaGx.cmake" ] || { echo "falta la copia para Tuna: bash scripts/fetch_sources.sh"; exit 1; }
BUILD="${BUILD_DIR:-$ROOT/build-runtime-$(uname -m)}"
JOBS="${JOBS:-$(nproc)}"

PRODUCTS=OFF
TARGET=mkw_tuna_runtime_audit
if [ "${TUNA_AUDIT:-0}" = 0 ] && [ -f "$WS/generated/build_shards/shards.cmake" ]; then
  PRODUCTS=ON
  TARGET=WiiCompiled
fi
echo "== runtime Tuna GX ($(uname -m)), juego traducido: $PRODUCTS, objetivo $TARGET"

EXTRA=()
[ -n "${TUNA_GLES_INCLUDE_DIR:-}" ] && EXTRA+=("-DTUNA_GLES_INCLUDE_DIR=$TUNA_GLES_INCLUDE_DIR")
# En la PC: x86-64-v2 alcanza (la consola compila con -mcpu=native).
cmake -S "$WS/runtime" -B "$BUILD" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMKW_TUNA_GX=ON -DMKW_BUILD_PRODUCTS=$PRODUCTS -DMKW_X86_CPU_PROFILE=v2 \
  -DMKW_ENABLE_OPENXR=OFF -DMKW_ENABLE_VOICECHAT=OFF "${EXTRA[@]}"
cmake --build "$BUILD" --target "$TARGET" -j "$JOBS"
if [ "$PRODUCTS" = ON ]; then
  echo "== listo: $(find "$BUILD" -maxdepth 2 -type f -name WiiCompiled | head -1)"
else
  echo "== el runtime compila (sin juego). Traduce con scripts/translate.sh y vuelve a correr esto."
fi
