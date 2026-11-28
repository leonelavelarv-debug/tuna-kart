// Tuna Kart: sin overlay de ajustes (imgui de Aurora). Las llamadas del
// runtime quedan como no-ops; los ajustes se leen de Config.toml.
#pragma once

namespace settings_overlay {
inline void InitializeRuntimeSettings() noexcept {}
inline void Draw() noexcept {}
inline bool StartupScreenVisible() noexcept { return false; }
inline void NotifyStrapInputAccepted() noexcept {}
inline void AdvancePresentedFrame() noexcept {}
inline void RefreshVrHudVirtualScreen() noexcept {}
inline void RequestFirstPersonToggle() noexcept {}
inline void ReleaseControllers() noexcept {}
} // namespace settings_overlay
