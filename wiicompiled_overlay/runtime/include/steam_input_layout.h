// Tuna Kart: sin Steam Input (no hay Steam en la consola).
#pragma once
#include <cstdint>

namespace SteamInputLayout {
inline void Initialize(bool, uint32_t) {}
inline void Release() noexcept {}
} // namespace SteamInputLayout
