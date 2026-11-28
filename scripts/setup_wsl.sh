#!/usr/bin/env bash
# Prepara Ubuntu (WSL) para Tuna Kart.
set -e
sudo apt-get update
sudo apt-get install -y git rsync patch pkg-config curl cmake ninja-build clang lld python3 \
  libgles2-mesa-dev libegl1-mesa-dev libsdl2-dev mesa-utils
# El traductor de WiiCompiled es .NET 8 (corre en la PC, no en la consola).
# Ubuntu 26.04 ya no trae dotnet-sdk-8.0: entonces el script oficial de
# Microsoft lo instala en ~/.dotnet y se enlaza en /usr/local/bin.
if ! command -v dotnet >/dev/null || ! dotnet --list-sdks 2>/dev/null | grep -q '^8\.'; then
  if ! sudo apt-get install -y dotnet-sdk-8.0; then
    sudo apt-get install -y libicu-dev || true
    curl -sSL https://dot.net/v1/dotnet-install.sh -o /tmp/dotnet-install.sh
    bash /tmp/dotnet-install.sh --channel 8.0 --install-dir "$HOME/.dotnet"
    sudo ln -sf "$HOME/.dotnet/dotnet" /usr/local/bin/dotnet
  fi
fi
dotnet --list-sdks
