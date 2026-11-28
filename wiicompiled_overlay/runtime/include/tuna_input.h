// Tuna Kart: mandos (SDL2). SDL vive en el hilo principal (tuna_host):
// ahí se atienden las altas y bajas de gamepads y se leen los mandos en cada
// vuelta; PADRead (hilo del juego) copia esa instantánea (hle/input/pad.cpp).
#pragma once

union SDL_Event;

void TunaInput_HandleSdlEvent(const SDL_Event& event);
void TunaInput_PollMainThread();
void TunaInput_Shutdown();
