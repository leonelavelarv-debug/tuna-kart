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
    clang-18 lld-18 llvm-18 cmake ninja-build pkg-config git ca-certificates python3 patch file \
    libsdl2-dev libgles-dev libegl-dev && rm -rf /var/lib/apt/lists/*
DOCKER
fi

# La compilación vive en un volumen de Docker (tuna-kart-aarch64): emulando
# ARM, leer y escribir miles de objetos en C: a través de WSL es muchísimo más
# lento. Al final se copian el ejecutable y sus archivos a build-aarch64/.
#   JOBS=n          compilaciones a la vez (por omisión, los núcleos)
#   SHARD_JOBS=n    de ellas, cuántas del juego traducido (las que comen
#                   memoria; por omisión, 1 por cada 3 GB que tenga Docker)
#   TUNA_LIMPIAR=1  borra el volumen y empieza de cero
VOL=tuna-kart-aarch64
if [ "${TUNA_LIMPIAR:-0}" = 1 ]; then docker volume rm -f "$VOL" >/dev/null 2>&1 || true; fi
docker volume create "$VOL" >/dev/null
echo "== compilando para la RG35XX H ($TARGET); emulando ARM puede tardar muchas horas la primera vez"
date

docker run --rm --platform linux/arm64 -v "$ROOT:/src" -v "$VOL:/build" -w /src \
  -e PRODUCTS=$PRODUCTS -e TARGET=$TARGET -e JOBS="${JOBS:-}" -e SHARD_JOBS="${SHARD_JOBS:-}" "$IMG" bash -c '
  set -e
  J=${JOBS:-$(nproc)}
  MEM_GB=$(awk "/MemTotal/ {print int(\$2/1048576)}" /proc/meminfo)
  SJ=${SHARD_JOBS:-$(( MEM_GB / 3 ))}
  [ "$SJ" -ge 1 ] || SJ=1
  echo "núcleos $(nproc), memoria ${MEM_GB} GB: $J compilaciones a la vez, $SJ del juego traducido"
  cmake -G Ninja -S /src/third_party/wiicompiled-tuna/runtime -B /build -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 \
        -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld-18 -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld-18 \
        -DMKW_TUNA_GX=ON -DMKW_BUILD_PRODUCTS=$PRODUCTS -DMKW_AARCH64_CPU=cortex-a53 \
        -DMKW_ENABLE_OPENXR=OFF -DMKW_ENABLE_VOICECHAT=OFF -DMKW_TRANSLATED_COMPILE_JOBS=$SJ
  cmake --build /build --target $TARGET -j"$J"
  if [ "$PRODUCTS" = ON ]; then
    BIN=$(find /build -maxdepth 2 -type f -name WiiCompiled | head -1)
    D=$(dirname "$BIN")
    mkdir -p /src/build-aarch64
    # Con símbolos: el perfil (TUNA_PROFILE) y los informes de cierre los usan.
    cp "$BIN" /src/build-aarch64/tunakart
    for f in dsp_coef.bin cacert.pem; do [ -f "$D/$f" ] && cp "$D/$f" /src/build-aarch64/; done
    [ -d "$D/wii_bootstrap" ] && rm -rf /src/build-aarch64/wii_bootstrap && cp -r "$D/wii_bootstrap" /src/build-aarch64/
    file /src/build-aarch64/tunakart 2>/dev/null || true
    echo "listo: build-aarch64/tunakart ($(du -h /src/build-aarch64/tunakart | cut -f1))"
  fi
'
date
