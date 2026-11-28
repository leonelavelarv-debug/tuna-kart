// Tuna: medición (tuna_stats.cpp). C.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TunaStats {
    int64_t gxNs;       // intérprete GX + grabador (hilo del juego) desde la última toma
    int64_t prepareNs;  // preparación de cuadros (hilo del renderer)
    uint32_t prepared;  // cuadros preparados
} TunaStats;
void tuna_stats_take(TunaStats* out);

// Perfilador por muestreo (TUNA_PROFILE=1).
void port_tuna_prof_thread(const char* name);
void port_tuna_prof_report(double seconds);

// Freno del juego: cuadros de atraso del renderer (gl_renderer.cpp) y el
// tope (TUNA_SYNC_LAG, 3 por defecto); esperas contadas.
int port_tuna_renderer_lag(void);
int port_tuna_sync_lag(void);
void port_tuna_note_wait(void);
uint32_t port_tuna_renderer_waits(void);

#ifdef __cplusplus
}
#endif
