#!/usr/bin/env bash
# Compila Tuna Kart para la RG35XX H dentro de Docker con emulación ARM64
# (como Tuna Galaxy): Ubuntu 24.04 (glibc 2.39; KNULLI trae 2.40), clang 18,
# SDL2 y GLES/EGL de Ubuntu para compilar (en la consola se usan los de
# KNULLI). Código para el Cortex-A53 (-mcpu=cortex-a53, no "native": en
# Docker native sería la CPU de qemu).
#
#   bash scripts/build_aarch64.sh            # runtime + tu juego traducido
#   TUNA_AUDIT=1 bash scripts/build_aarch64.sh   # solo el runtime, para probar
#
# El juego traducido son ~28 000 funciones en C++: emulando ARM la primera
# vez puede tardar muchas horas. Déjalo correr; las siguientes solo
# recompilan lo que cambia (build-aarch64/ se conserva).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WS="$ROOT/third_party/wiicompiled-tuna"
IMG=tuna-kart-build-arm64
[ -f "$WS/runtime/cmake/TunaGx.cmake" ] || { echo "falta la copia para Tuna: bash scripts/fetch_sources.sh"; exit 1; }

PRODUCTS=OFF
TARGET=mkw_tuna_runtime_audit
if [ "${TUNA_AUDIT:-0}" = 0 ]; then
  [ -f "$WS/generated/build_shards/shards.cmake" ] || { echo "falta el juego traducido: bash scripts/translate.sh (o TUNA_AUDIT=1)"; exit 1; }
  PRODUCTS=ON
  TARGET=WiiCompiled
fi

if ! docker image inspect "$IMG" >/dev/null 2>&1; then
  docker run --privileged --rm tonistiigi/binfmt --install arm64 >/dev/null
  docker build --platform linux/arm64 -t "$IMG" - <<'DOCKER'
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    clang-18 lld-18 llvm-18 cmake ninja-build pkg-config git ca-certificates python3 patch \
    libsdl2-dev libgles-dev libegl-dev && rm -rf /var/lib/apt/lists/*
DOCKER
fi

docker run --rm --platform linux/arm64 -v "$ROOT:/src" -w /src -e PRODUCTS=$PRODUCTS -e TARGET=$TARGET "$IMG" bash -c '
  set -e
  cmake -G Ninja -S third_party/wiicompiled-tuna/runtime -B build-aarch64 -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 \
        -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld-18 -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld-18 \
        -DMKW_TUNA_GX=ON -DMKW_BUILD_PRODUCTS=$PRODUCTS -DMKW_AARCH64_CPU=cortex-a53 \
        -DMKW_ENABLE_OPENXR=OFF -DMKW_ENABLE_VOICECHAT=OFF
  cmake --build build-aarch64 --target $TARGET -j"$(nproc)"
  if [ "$PRODUCTS" = ON ]; then
    BIN=$(find build-aarch64 -maxdepth 2 -type f -name WiiCompiled | head -1)
    # Con símbolos: el perfil (TUNA_PROFILE) y los informes de cierre los usan.
    cp "$BIN" build-aarch64/tunakart
    echo "listo: build-aarch64/tunakart"
  fi
'
