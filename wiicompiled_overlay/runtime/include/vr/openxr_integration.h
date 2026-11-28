// Tuna Kart: sin OpenXR. Las pocas llamadas que quedan en el runtime (mandos,
// apagado) son no-ops.
#pragma once
#include <cstdint>
#include <string>

namespace mkw::vr {
inline void OpenXRShutdownBeforeAurora() noexcept {}
inline void OpenXRServiceProducerFrameBoundary() noexcept {}
inline bool OpenXRIsRunning() noexcept { return false; }
inline void OpenXRApplyControllerState() noexcept {}
inline std::string OpenXRLastError() { return "OpenXR no está en Tuna Kart"; }
inline void OpenXRRequestRecenter() noexcept {}
} // namespace mkw::vr
