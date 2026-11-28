// Tuna host: la ventana y la presentación de Tuna GX, en lugar de las de
// Aurora. SDL2 (el del sistema en KNULLI) abre una ventana con un contexto
// GLES 3.2 sobre EGL (KMSDRM en la consola; X11/Wayland en la PC) y el
// renderer de Tuna dibuja ahí el último cuadro grabado.
//
// Todo corre en el hilo que llamó a tuna_host_init (el hilo principal del
// runtime, donde también corren las fibras del juego).
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TunaHostConfig {
    const char* title;            // título de la ventana
    int width, height;            // tamaño de la ventana (en la consola: la pantalla)
    int fullscreen;               // 1: pantalla completa (por defecto en la consola)
    int vsync;                    // 1: SDL_GL_SetSwapInterval(1)
    int efbScale;                 // multiplicador del EFB de 640x456 (1 = nativo)
    const char* shaderCachePath;  // archivo de programas GLES enlazados (o NULL)
} TunaHostConfig;

// Abre la ventana y el contexto, e inicia el renderer. 0 si falló (el
// motivo queda en tuna_host_error()).
int tuna_host_init(const TunaHostConfig* config);
const char* tuna_host_error(void);
void tuna_host_shutdown(void);

// Eventos de SDL2. Cada evento pasa por el callback (los mandos y el audio
// del runtime lo usan); devuelve 1 si se pidió cerrar la ventana.
typedef void (*TunaHostEventCallback)(const void* sdlEvent, void* user);
void tuna_host_set_event_callback(TunaHostEventCallback callback, void* user);
int tuna_host_pump_events(void);

// Presenta: si Tuna grabó un cuadro nuevo lo prepara, lo dibuja en el EFB y
// pasa su copia al XFB a la pantalla (con barras si no cabe), y cambia de
// búfer. Con black = 1 presenta negro (VISetBlack). Devuelve 1 si cambió la
// pantalla.
int tuna_host_present(int black);

// Tamaño del área de dibujo en píxeles.
void tuna_host_surface_size(uint32_t* width, uint32_t* height);

// Cuadros presentados desde el inicio.
uint64_t tuna_host_presented_frames(void);

#ifdef __cplusplus
}
#endif
