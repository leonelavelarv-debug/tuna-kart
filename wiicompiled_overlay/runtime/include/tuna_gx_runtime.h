// Tuna Kart: lo que el resto del runtime de WiiCompiled usaba de la capa GX
// vieja (hle/gx), ahora servido por la capa de Tuna.
#pragma once
#include <cstdint>

// DMA del invitado sobre RAM (DCInvalidate, ARQ, DVD...): marca las páginas
// para que las texturas y arreglos guardados se vuelvan a leer.
extern "C" void GxNotifyGuestRamDmaWrite(uint32_t addr, uint32_t size);

// Cuadros presentados (lo leía dynamic_aspect.cpp; ahora main.cpp/vi.cpp).
extern "C" int g_gxFrameCount;
