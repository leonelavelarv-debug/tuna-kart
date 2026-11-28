#pragma once

// Tuna Kart: los eventos de la ventana para el hilo del juego. La ventana,
// SDL2 y los mandos viven en el hilo principal (tuna_host_run); el juego
// solo mira si se pidió salir (cerrar la ventana, SIGTERM de PortMaster).
//
// Sustituye al aurora_events.h de WiiCompiled (borrado de la copia).

#include "tuna_host.h"

#include <cstdlib>

// Salida normal. Puede llegar dentro de una fibra del juego: se termina el
// proceso sin destructores (como hacía WiiCompiled al cerrar la ventana).
[[noreturn]] inline void TunaEvents_ExitNow() noexcept {
    std::_Exit(EXIT_SUCCESS);
}

// En cada retrace y en cada presentación del juego.
inline void TunaEvents_Service() {
    if (tuna_host_quit_requested()) {
        TunaEvents_ExitNow();
    }
}
