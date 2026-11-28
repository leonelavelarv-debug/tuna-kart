// Tuna host: el frontend de Tuna para la consola (como knulli_main.cpp de
// Tuna Galaxy) y la presentación de Tuna GX. Sustituye por completo a la
// ventana, el bucle de cuadro y los eventos de Aurora.
//
// Hilos (como en Tuna Galaxy):
//   principal    tuna_host_init + tuna_host_run: eventos de SDL2, mandos,
//                update/render del último cuadro grabado, presentación y
//                SwapWindow con vsync; estadísticas cada 10 s; perfil
//   juego        el runtime y sus fibras: graba los comandos GX (Tuna GX) y
//                lleva su propio retrace de 59.94 Hz (vi.cpp)
//   preparación  del renderer: arma cada cuadro y sube sus datos (contexto
//                EGL compartido); otro para compilar shaders
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TunaHostConfig {
    const char* title;     // título de la ventana
    int width, height;     // ventana en la PC (en pantalla completa: la pantalla)
    int fullscreen;        // 1 pantalla completa (la consola), 0 ventana
    int vsync;             // 1: SwapWindow espera al refresco
    int efbScale;          // EFB de 640x456 × N; 0 = TUNA_SCALE (1 por defecto)
    const char* cacheDir;  // caché de programas GLES (shaders.bin / shaders-vstex.bin)
} TunaHostConfig;

// Hilo principal: SDL2 (video, gamepads), GLES 3.2 sobre EGL, renderer de
// Tuna GX y EFB. Decide si el vertex shader lee sus datos de texturas
// (Mali-G31: 0 storage buffers en el vertex shader; TUNA_VS_TEX=auto|1|0).
// 0 si falló: el motivo en tuna_host_error() y una pantalla de color.
int tuna_host_init(const TunaHostConfig* config);
const char* tuna_host_error(void);
void tuna_host_shutdown(void);

// Cada vuelta del bucle, en el hilo principal: los eventos de SDL2 pasan por
// event (altas y bajas de gamepads...) y después input lee los mandos.
typedef void (*TunaHostEventCallback)(const void* sdlEvent, void* user);
typedef void (*TunaHostInputCallback)(void* user);
void tuna_host_set_event_callback(TunaHostEventCallback callback, void* user);
void tuna_host_set_input_callback(TunaHostInputCallback callback, void* user);

// Bucle del hilo principal hasta que *done != 0 (el juego terminó) o se pida
// salir (cerrar la ventana, SIGTERM de PortMaster): devuelve 1 si se pidió
// salir, 0 si terminó el juego.
int tuna_host_run(volatile int* done);
// Pide salir desde cualquier hilo.
void tuna_host_request_quit(void);
int tuna_host_quit_requested(void);

// VISetBlack del juego (cualquier hilo).
void tuna_host_set_black(int black);

// Depuración (TUNA_DEBUG=1): L3 cambia la vista del render en vivo, R3
// vuelca al log lo que se dibuja en los 6 cuadros siguientes. El callback de
// mandos pasa aquí el estado de los dos botones.
void tuna_host_debug_buttons(int l3, int r3);

void tuna_host_surface_size(uint32_t* width, uint32_t* height);
uint64_t tuna_host_presented_frames(void);

#ifdef __cplusplus
}
#endif
