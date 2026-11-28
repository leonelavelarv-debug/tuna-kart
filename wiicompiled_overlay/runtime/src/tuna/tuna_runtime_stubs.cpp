// Tuna Kart: lo que queda fuera del runtime de WiiCompiled sin Aurora.
//
// Cada bloque reemplaza un archivo borrado de la copia para Tuna (ver
// tools/tuna_drop.txt): mismas funciones, sin el hardware o el servicio que
// atendían. Así el resto del runtime compila sin #if.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "bluetooth/bt_controller.h"
#include "discord_presence.h"
#include "gx_guest_write.h"
#include "gx_thread.h"
#include "input_bindings.h"
#include "motion_trick.h"
#include "physical_wheel.h"
#include "tuna_gx_runtime.h"
#include "wii_remote_input.h"
#include "wiimote_host.h"

#include <dolphin/vi.h>

// ------------------------------------------------------------- capa GX --
extern "C" int g_gxFrameCount = 0;

extern "C" void GxNotifyGuestRamDmaWrite(uint32_t addr, uint32_t size) {
    GxGuestWrite::NotifyWrite(addr, size);
}

// El hilo GX de WiiCompiled era el productor de Aurora. Tuna procesa la FIFO
// en el hilo que la vacía (GXFlush / draw done): no hay hilo GX.
namespace GxThread {
void Configure(bool) {}
bool Enabled() noexcept { return false; }
bool IsGxThread() noexcept { return false; }
void Start() {}
void Stop() {}
void Drain() {}
void FlushFifo() {}
void SetWaitCallback(void (*)()) {}
uint32_t NativeThreadId() noexcept { return 0; }
std::string FormatStatsAndReset(double, uint32_t) { return {}; }
void PostFifoWord(uint32_t, uint32_t) {}
void PostFifoBytes(const uint8_t*, uint32_t) {}
namespace detail {
void PostRecord(Invoke invoke, const void* payload, uint32_t payloadBytes) {
    invoke(static_cast<const uint8_t*>(payload), payloadBytes);
}
} // namespace detail
} // namespace GxThread

namespace GxGuestWrite {
void InstallAuroraHooks() {}
} // namespace GxGuestWrite

// Del VI de Aurora (aurora-main/lib/dolphin/vi): el modo de video y la
// escala los decide el host de Tuna (el EFB es el del juego).
void VIConfigure(const GXRenderModeObj*) {}
void VISetFrameBufferScale(float) {}
void VILockAspectRatio(int, int) {}
void VIUnlockAspectRatio() {}

// ------------------------------------------- Wii Remote (sin Bluetooth) --
// La consola no tiene Wii Remotes: el juego se juega con el mando de
// GameCube (pad.cpp). WPAD/KPAD ven los cuatro canales vacíos.
namespace {
class NoRemotes final : public Bluetooth::RemoteHost {
public:
    bool IsAttached(size_t) const override { return false; }
    bool ConsumeWake(size_t) override { return false; }
    bool PopInputReport(size_t, std::vector<uint8_t>&) override { return false; }
    void SendOutputReport(size_t, const uint8_t*, size_t) override {}
    void OnLinkStateChanged(size_t, Bluetooth::LinkState) override {}
    void OnGuestDisconnect(size_t) override {}
    void OnGuestInquiry(bool) override {}
    const char* DeviceName(size_t) const override { return "Nintendo RVL-CNT-01"; }
};
} // namespace

namespace Wiimote {
void ConfigureSdlHints(bool) {}
void Initialize() {}
void Shutdown() {}
Bluetooth::RemoteHost& Host() {
    static NoRemotes host;
    return host;
}
SlotInfo Slot(size_t) { return {}; }
PairingInfo Pairing() { return {}; }
void StartPairing() {}
void Disconnect(size_t) {}
std::string PlatformNotice() { return {}; }
size_t WaitingRemotes() { return 0; }
} // namespace Wiimote

namespace WiiRemoteInput {
void ConfigureSdlHints(bool) {}
Kind KindForName(const char*) { return Kind::NotWii; }
Kind KindForPort(uint32_t) { return Kind::NotWii; }
const char* KindLabel(Kind) { return "GameCube"; }
Kind EffectiveKind(uint32_t) { return Kind::NotWii; }
bool IsRemoteChannel(uint32_t) { return false; }
bool IsVrControllerChannel(uint32_t) { return false; }
bool ReadKpadSample(uint32_t, KpadSample&) { return false; }
bool ReadAccelDebug(uint32_t, float[3], float[3]) { return false; }
void StartAccelCalibration(uint32_t) {}
void ClearAccelCalibration(uint32_t) {}
bool IsAccelCalibrating(uint32_t) { return false; }
float AccelCalibrationProgress() { return 0.0f; }
std::optional<std::array<double, 3>> ReadAccelOffset(uint32_t) { return std::nullopt; }
const char* AccelCalibrationMessage(uint32_t) { return ""; }
void HideRemotesFromPad(PADStatus*, uint32_t) {}
void Poll() {}
void RescanNow() {}
bool IsScanning() { return false; }
bool PeriodicRescanEnabled() { return false; }
uint32_t ScanCount() { return 0; }
} // namespace WiiRemoteInput

namespace mkw::vr {
void OpenXRSetWiiRemoteRumble(bool) noexcept {}
} // namespace mkw::vr

// ------------------------------------- mapeos de Dolphin, agitar, volante --
namespace InputBindings {
void Reload() noexcept {}
void SetInputBlocked(bool) noexcept {}
bool InputBlocked() noexcept { return false; }
void Apply(PADStatus*) noexcept {}
std::string GetExpression(uint32_t, size_t) noexcept { return {}; }
bool SetExpression(uint32_t, size_t, const std::string&, std::string& error) noexcept {
    error = "Tuna Kart no usa expresiones de Dolphin";
    return false;
}
bool IsActive(uint32_t, size_t) noexcept { return false; }
std::string DefaultDolphinConfigPath() noexcept { return {}; }
int ImportDolphinConfig(const std::string&, int, uint32_t, std::string&, std::string& error) noexcept {
    error = "Tuna Kart no usa expresiones de Dolphin";
    return 0;
}
} // namespace InputBindings

namespace MotionTrick {
bool Enabled() noexcept { return false; }
void SetEnabled(bool) noexcept {}
int Sensitivity() noexcept { return 0; }
void SetSensitivity(int) noexcept {}
bool PortHasMotion(uint32_t) noexcept { return false; }
void Apply(PADStatus*) noexcept {}
} // namespace MotionTrick

namespace physical_wheel {
bool ReadPad(PADStatus&, bool, bool) { return false; }
void DrawSettings() {}
bool SteeringSnapshot(float&) { return false; }
bool Motor(int, unsigned) { return false; }
void Shutdown() {}
} // namespace physical_wheel

// ------------------------------------------------------------- Discord --
namespace DiscordPresence {
void Initialize(const std::string&, const std::string&) {}
void SetClient(const std::string&) {}
void SetActivity(Activity) {}
void Reset() {}
void Shutdown() {}
} // namespace DiscordPresence
