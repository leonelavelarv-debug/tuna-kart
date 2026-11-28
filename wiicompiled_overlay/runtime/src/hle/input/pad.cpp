// Tuna Kart: PAD (mando de GameCube) sobre SDL2.
//
// Con Aurora, PADRead venía de aurora_pad (SDL3) con el mapeo de botones,
// la vibración, el volante USB, los mandos de VR y los Wii Remote reales.
// Aquí el mando de la consola (o cualquier gamepad de SDL2) es el mando de
// GameCube del puerto 1, y los demás gamepads conectados ocupan los puertos
// 2 a 4. Mario Kart Wii acepta el mando de GameCube en todos sus menús.
//
// Mapeo (posiciones de SDL, no letras impresas):
//   A (abajo) -> A      B (derecha) -> B     X (izquierda) -> X   Y (arriba) -> Y
//   L1 -> L             R1 -> R              L2 -> Z              R2 -> R (análogo)
//   Select -> Z         Start -> Start       cruceta -> cruceta
//   stick izquierdo -> stick, stick derecho -> C-stick
// TUNA_PAD_SWAP_AB=1 intercambia A/B y X/Y (mandos con letras de Nintendo).
// Con TUNA_DEBUG=1, L3 y R3 del puerto 1 son los de depuración de Tuna.
//
// Teclado (para probar en la PC; se suma al puerto 1, TUNA_KEYBOARD=0 lo apaga):
//   flechas -> stick     X -> A      Z -> B      C -> X      S -> Y
//   A -> L               D / Shift -> R          Q -> Z      Enter -> Start
//   I J K L -> cruceta   teclado numérico 8 4 2 6 -> C-stick
//
// Hilos (como en Tuna Galaxy): SDL2 vive en el hilo principal (tuna_host).
// Ahí TunaInput_PollMainThread lee los mandos en cada vuelta y deja una
// instantánea; PADRead, en el hilo del juego, solo la copia. La vibración
// pedida por el juego se aplica en la siguiente vuelta.
#include "hle_stubs.h"
#include "memory.h"
#include "hle/controller_status_contract.h"
#include "runtime_log.h"
#include "tuna_host.h"
#include "tuna_input.h"

#include <SDL.h>
#include <dolphin/pad.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace {

std::atomic<bool> g_rumbleEnabled{true};
std::mutex g_padMutex;
// Solo el hilo principal toca g_ports y SDL.
SDL_GameController* g_ports[PAD_CHANMAX] = {};
bool g_padInitialized = false;
bool g_swapAB = false;
bool g_keyboard = true;
// Instantánea para el hilo del juego (con g_padMutex).
PADStatus g_snapshot[PAD_CHANMAX] = {};
uint32_t g_snapshotRumble = 0;
// Vibración pedida: -1 nada, si no PAD_MOTOR_*.
std::atomic<int> g_motorRequest[PAD_CHANMAX] = {-1, -1, -1, -1};

SDL_JoystickID InstanceId(SDL_GameController* pad) {
    return pad ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) : -1;
}

void OpenLocked(int deviceIndex) {
    if (!SDL_IsGameController(deviceIndex)) {
        return;
    }
    const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(deviceIndex);
    for (SDL_GameController* pad : g_ports) {
        if (pad && InstanceId(pad) == id) {
            return;
        }
    }
    for (uint32_t port = 0; port < PAD_CHANMAX; ++port) {
        if (!g_ports[port]) {
            g_ports[port] = SDL_GameControllerOpen(deviceIndex);
            if (g_ports[port]) {
                RT_LOG(RT_TAG_RUNTIME) << "pad: puerto " << (port + 1) << " <- "
                                       << SDL_GameControllerName(g_ports[port]) << std::endl;
            }
            return;
        }
    }
}

void CloseLocked(SDL_JoystickID id) {
    for (uint32_t port = 0; port < PAD_CHANMAX; ++port) {
        if (g_ports[port] && InstanceId(g_ports[port]) == id) {
            RT_LOG(RT_TAG_RUNTIME) << "pad: puerto " << (port + 1) << " desconectado" << std::endl;
            SDL_GameControllerClose(g_ports[port]);
            g_ports[port] = nullptr;
        }
    }
}

void EnsureInitLocked() {
    if (g_padInitialized) {
        return;
    }
    g_padInitialized = true;
    const char* swap = std::getenv("TUNA_PAD_SWAP_AB");
    g_swapAB = swap && std::strcmp(swap, "0") != 0;
    const char* kb = std::getenv("TUNA_KEYBOARD");
    g_keyboard = !(kb && std::strcmp(kb, "0") == 0);
    // SDL_INIT_GAMECONTROLLER ya lo inició tuna_host_init.
    if (const char* db = std::getenv("SDL_GAMECONTROLLERCONFIG_FILE")) {
        SDL_GameControllerAddMappingsFromFile(db);
    }
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        OpenLocked(i);
    }
    for (PADStatus& s : g_snapshot) {
        s.err = PAD_ERR_NO_CONTROLLER;
    }
}

int8_t Stick(SDL_GameController* pad, SDL_GameControllerAxis axis, bool invert) {
    // El stick del mando de GameCube llega a unos ±100 en la diagonal y ±110
    // en los ejes; con zona muerta del 12 %.
    int v = SDL_GameControllerGetAxis(pad, axis);
    if (invert) {
        v = -v - 1;
    }
    const float f = static_cast<float>(v) / 32767.0f;
    const float dead = 0.12f;
    const float a = std::fabs(f);
    if (a < dead) {
        return 0;
    }
    const float scaled = (a - dead) / (1.0f - dead) * 100.0f;
    return static_cast<int8_t>(std::lround(std::copysign(std::min(scaled, 100.0f), f)));
}

uint8_t Trigger(SDL_GameController* pad, SDL_GameControllerAxis axis) {
    const int v = SDL_GameControllerGetAxis(pad, axis);
    return static_cast<uint8_t>(std::clamp(v * 255 / 32767, 0, 255));
}

void ReadPortLocked(SDL_GameController* pad, PADStatus& s) {
    auto held = [pad](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(pad, b) != 0; };
    const SDL_GameControllerButton south = g_swapAB ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    const SDL_GameControllerButton east = g_swapAB ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    const SDL_GameControllerButton west = g_swapAB ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_X;
    const SDL_GameControllerButton north = g_swapAB ? SDL_CONTROLLER_BUTTON_X : SDL_CONTROLLER_BUTTON_Y;
    uint16_t b = 0;
    if (held(south)) b |= PAD_BUTTON_A;
    if (held(east)) b |= PAD_BUTTON_B;
    if (held(west)) b |= PAD_BUTTON_X;
    if (held(north)) b |= PAD_BUTTON_Y;
    if (held(SDL_CONTROLLER_BUTTON_START)) b |= PAD_BUTTON_START;
    if (held(SDL_CONTROLLER_BUTTON_BACK)) b |= PAD_TRIGGER_Z;
    if (held(SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= PAD_BUTTON_UP;
    if (held(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= PAD_BUTTON_DOWN;
    if (held(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= PAD_BUTTON_LEFT;
    if (held(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= PAD_BUTTON_RIGHT;

    uint8_t tl = Trigger(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    uint8_t tr = Trigger(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    // L2 es Z (en la RG35XX H es un botón digital que SDL da como eje).
    if (tl > 128) b |= PAD_TRIGGER_Z;
    tl = 0;
    // Los gatillos digitales solo cuentan a fondo, como el clic del de GameCube.
    if (held(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) {
        b |= PAD_TRIGGER_L;
        tl = 255;
    }
    if (held(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) || tr > 230) {
        b |= PAD_TRIGGER_R;
        tr = 255;
    }
    s.button = b;
    s.stickX = Stick(pad, SDL_CONTROLLER_AXIS_LEFTX, false);
    s.stickY = Stick(pad, SDL_CONTROLLER_AXIS_LEFTY, true);
    s.substickX = Stick(pad, SDL_CONTROLLER_AXIS_RIGHTX, false);
    s.substickY = Stick(pad, SDL_CONTROLLER_AXIS_RIGHTY, true);
    s.triggerL = tl;
    s.triggerR = tr;
    s.analogA = (b & PAD_BUTTON_A) ? 255 : 0;
    s.analogB = (b & PAD_BUTTON_B) ? 255 : 0;
    s.err = PAD_ERR_NONE;
}

// Suma el teclado al estado del puerto 1. Devuelve true si se usó alguna tecla.
bool ReadKeyboardLocked(PADStatus& s) {
    int count = 0;
    const Uint8* k = SDL_GetKeyboardState(&count);
    if (!k) {
        return false;
    }
    auto down = [k, count](SDL_Scancode sc) { return sc < count && k[sc] != 0; };
    uint16_t b = 0;
    if (down(SDL_SCANCODE_X)) b |= PAD_BUTTON_A;
    if (down(SDL_SCANCODE_Z)) b |= PAD_BUTTON_B;
    if (down(SDL_SCANCODE_C)) b |= PAD_BUTTON_X;
    if (down(SDL_SCANCODE_S)) b |= PAD_BUTTON_Y;
    if (down(SDL_SCANCODE_RETURN) || down(SDL_SCANCODE_KP_ENTER)) b |= PAD_BUTTON_START;
    if (down(SDL_SCANCODE_Q)) b |= PAD_TRIGGER_Z;
    if (down(SDL_SCANCODE_A)) b |= PAD_TRIGGER_L;
    if (down(SDL_SCANCODE_D) || down(SDL_SCANCODE_LSHIFT) || down(SDL_SCANCODE_RSHIFT)) b |= PAD_TRIGGER_R;
    if (down(SDL_SCANCODE_I)) b |= PAD_BUTTON_UP;
    if (down(SDL_SCANCODE_K)) b |= PAD_BUTTON_DOWN;
    if (down(SDL_SCANCODE_J)) b |= PAD_BUTTON_LEFT;
    if (down(SDL_SCANCODE_L)) b |= PAD_BUTTON_RIGHT;
    auto axis = [&down](SDL_Scancode neg, SDL_Scancode pos) -> int {
        return (down(pos) ? 100 : 0) - (down(neg) ? 100 : 0);
    };
    const int sx = axis(SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT);
    const int sy = axis(SDL_SCANCODE_DOWN, SDL_SCANCODE_UP);
    const int cx = axis(SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_6);
    const int cy = axis(SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_8);
    const bool used = b || sx || sy || cx || cy;
    s.button |= b;
    if (sx) s.stickX = static_cast<int8_t>(sx);
    if (sy) s.stickY = static_cast<int8_t>(sy);
    if (cx) s.substickX = static_cast<int8_t>(cx);
    if (cy) s.substickY = static_cast<int8_t>(cy);
    if (b & PAD_TRIGGER_L) s.triggerL = 255;
    if (b & PAD_TRIGGER_R) s.triggerR = 255;
    if (b & PAD_BUTTON_A) s.analogA = 255;
    if (b & PAD_BUTTON_B) s.analogB = 255;
    return used;
}

void WritePadStatus(uint32_t base, const PADStatus& status) {
    const auto guestStatus = PadStatusContract::Encode({
        status.button,
        status.stickX,
        status.stickY,
        status.substickX,
        status.substickY,
        status.triggerL,
        status.triggerR,
        status.analogA,
        status.analogB,
        status.err,
    });
    uint8_t* dst = Memory::GetPointer(base, guestStatus.size());
    std::memcpy(dst, guestStatus.data(), guestStatus.size());
}

} // namespace

// ------------------------------------------------- hilo principal (SDL2) --
void TunaInput_HandleSdlEvent(const SDL_Event& ev) {
    std::lock_guard<std::mutex> lock(g_padMutex);
    EnsureInitLocked();
    if (ev.type == SDL_CONTROLLERDEVICEADDED) {
        OpenLocked(ev.cdevice.which);
    } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
        CloseLocked(ev.cdevice.which);
    }
}

void TunaInput_PollMainThread() {
    std::lock_guard<std::mutex> lock(g_padMutex);
    EnsureInitLocked();
    uint32_t rumble = 0;
    for (uint32_t port = 0; port < PAD_CHANMAX; ++port) {
        SDL_GameController* pad = g_ports[port];
        PADStatus s{};
        if (pad && SDL_GameControllerGetAttached(pad)) {
            ReadPortLocked(pad, s);
            if (SDL_GameControllerHasRumble(pad)) {
                rumble |= PAD_CHAN0_BIT >> port;
            }
            const int motor = g_motorRequest[port].exchange(-1);
            if (motor == PAD_MOTOR_RUMBLE) {
                SDL_GameControllerRumble(pad, 0x6000, 0x6000, 1000);
            } else if (motor >= 0) {
                SDL_GameControllerRumble(pad, 0, 0, 0);
            }
            if (port == 0) {
                tuna_host_debug_buttons(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSTICK),
                                        SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSTICK));
            }
        } else if (!(port == 0 && g_keyboard)) {
            s.err = PAD_ERR_NO_CONTROLLER;
        }
        if (port == 0 && g_keyboard) {
            ReadKeyboardLocked(s);
        }
        g_snapshot[port] = s;
    }
    g_snapshotRumble = rumble;
}

void TunaInput_Shutdown() {
    std::lock_guard<std::mutex> lock(g_padMutex);
    for (SDL_GameController*& pad : g_ports) {
        if (pad) {
            SDL_GameControllerClose(pad);
            pad = nullptr;
        }
    }
}

extern "C" bool PAD_HLE_RumbleEnabled()
{
    return g_rumbleEnabled.load(std::memory_order_relaxed);
}

extern "C" void PAD_HLE_SetRumbleEnabled(bool enabled)
{
    g_rumbleEnabled.store(enabled, std::memory_order_relaxed);
}

extern "C" uint32_t PAD__Init_HLE()
{
    return 1u;  // los mandos los abre el hilo principal
}
PPC_NATIVE_OVERRIDE(801AF2F0, PAD__Init_HLE, uint32_t, (), ());

// PADRead: el estado de los cuatro puertos en la memoria del invitado.
extern "C" uint32_t PAD__Read_HLE(uint32_t statusPtr)
{
    if (statusPtr == 0) {
        return 0;
    }
    PADStatus statuses[PAD_CHANMAX]{};
    uint32_t rumbleMask = 0;
    {
        std::lock_guard<std::mutex> lock(g_padMutex);
        if (g_padInitialized) {
            std::memcpy(statuses, g_snapshot, sizeof(statuses));
            rumbleMask = g_snapshotRumble;
        } else {
            for (PADStatus& s : statuses) {
                s.err = PAD_ERR_NO_CONTROLLER;
            }
        }
    }
    try {
        for (uint32_t i = 0; i < PAD_CHANMAX; ++i) {
            WritePadStatus(statusPtr + static_cast<uint32_t>(i * PadStatusContract::kGuestStatusSize),
                           statuses[i]);
        }
    } catch (const Memory::AccessViolation&) {
        return 0;
    }
    return rumbleMask;
}
PPC_NATIVE_OVERRIDE(801AF44C, PAD__Read_HLE, uint32_t, (uint32_t statusPtr), (statusPtr));

extern "C" uint32_t PAD__Reset_HLE(uint32_t)
{
    return 1u;
}
PPC_NATIVE_OVERRIDE(801AF0DC, PAD__Reset_HLE, uint32_t, (uint32_t mask), (mask));

extern "C" uint32_t PAD__Recalibrate_HLE(uint32_t)
{
    return 1u;
}
PPC_NATIVE_OVERRIDE(801AF1E4, PAD__Recalibrate_HLE, uint32_t, (uint32_t mask), (mask));

// Del SDK de Aurora: la vibración de un puerto (WPADControlMotor también
// llega aquí, wpad.cpp).
void PADControlMotor(u32 chan, u32 command)
{
    if (chan >= PAD_CHANMAX) {
        return;
    }
    g_motorRequest[chan].store(static_cast<int>(command));
}
extern "C" void PAD__ControlMotor_HLE(int32_t chan, uint32_t command)
{
    if (command == PAD_MOTOR_RUMBLE && !g_rumbleEnabled.load(std::memory_order_relaxed)) {
        command = PAD_MOTOR_STOP;
    }
    if (chan >= 0) {
        PADControlMotor(static_cast<u32>(chan), command);
    }
}
PPC_NATIVE_OVERRIDE_VOID(801AF908, PAD__ControlMotor_HLE, (int32_t chan, uint32_t command), (chan, command));
