#pragma once

// Tuna Kart: sustituye al aurora_events.h de WiiCompiled. Las mismas
// funciones que usan vi.cpp, fiber_manager.cpp, sc.cpp y main.cpp, pero los
// eventos y el cuadro son los del host de Tuna (SDL2 + GLES, tuna_host.h).
//
// Sin relación de aspecto dinámica: la pantalla de la RG35XX H es 640x480
// (4:3), que es la imagen nativa del juego. Con video.widescreen = true en
// Config.toml el juego dibuja 16:9 anamórfico y el host lo estira.

#include "runtime_config.h"
#include "fiber_manager.h"
#include "tuna_host.h"
#include "tuna_input.h"

#include <cstdint>
#include <cstdlib>

extern "C" bool g_dynamicAspectRatioEnabled;
inline void ConfigureMkwDynamicAspect(bool, bool, uint32_t, uint32_t) {}
inline void SetMkwForceAspect(bool) {}
inline void UpdateMkwDynamicAspectSurface(uint32_t, uint32_t) {}
inline void AssertMkwOffscreenScreenBypass() {}

namespace WindowPlacementPersistence {
inline void Flush(bool = false) {}
} // namespace WindowPlacementPersistence

// Cerrar la ventana (o SIGTERM de PortMaster al salir) es una salida normal.
// Puede llegar dentro de una fibra del juego: se termina el proceso sin pasar
// por los destructores del runtime (igual que hacía WiiCompiled).
[[noreturn]] inline void ExitForAuroraWindowClose() noexcept {
    TunaInput_Shutdown();
    std::_Exit(EXIT_SUCCESS);
}

namespace TunaEvents {
inline void Dispatch(const void* sdlEvent, void*) {
    TunaInput_HandleSdlEvent(*static_cast<const SDL_Event*>(sdlEvent));
}
} // namespace TunaEvents

// Eventos de la ventana y de los mandos.
inline void UpdateAuroraAndProcessEvents() {
    tuna_host_set_event_callback(&TunaEvents::Dispatch, nullptr);
    if (tuna_host_pump_events()) {
        ExitForAuroraWindowClose();
    }
}

inline void ServicePendingAuroraEventsOnScheduler() {}
inline void ApplyPendingMkwDynamicAspectSurface() {}
