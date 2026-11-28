#!/usr/bin/env bash
# Prepara Ubuntu (WSL) para Tuna Kart.
set -e
sudo apt-get update
sudo apt-get install -y git rsync patch pkg-config cmake ninja-build clang lld python3 \
  libgles2-mesa-dev libegl1-mesa-dev libsdl2-dev mesa-utils
# El traductor de WiiCompiled es .NET 8 (corre en la PC, no en la consola).
if ! command -v dotnet >/dev/null; then
  sudo apt-get install -y dotnet-sdk-8.0 || echo "AVISO: instala .NET 8 SDK a mano (https://dotnet.microsoft.com)"
fi
dotnet --version 2>/dev/null || true
