// Tuna Kart: mandos (SDL2). pad.cpp los abre y los lee; el bucle de eventos
// del host le pasa las altas y bajas de gamepads.
#pragma once

union SDL_Event;

void TunaInput_HandleSdlEvent(const SDL_Event& event);
void TunaInput_Shutdown();
