// Tuna GX: la GPU de Tuna (intérprete de comandos GX, grabador de cuadros y
// renderer GLES para la Mali-G31) como biblioteca para el runtime de
// WiiCompiled, en lugar de Aurora + Dawn.
//
// El juego recompilado sigue usando su propio SDK GX: escribe comandos al
// write-gather pipe (0xCC008000) y el runtime los pasa aquí tal cual. Tuna los
// interpreta como la GPU real (registros BP/CP/XF, listas de display, copias
// del EFB) y graba cuadros que el renderer dibuja en el hilo principal.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Dónde vive la memoria de la Wii en el host. Las direcciones físicas
// 0x00000000.. caen en mem1 y 0x10000000.. en mem2.
void tuna_gx_set_memory(uint8_t* mem1, uint32_t mem1Size, uint8_t* mem2, uint32_t mem2Size);

// Arranca el grabador (antes del primer comando).
void tuna_gx_init(void);

// Bytes del write-gather pipe, en el orden y tamaño en que el juego los
// escribe (stb/sth/stw/stfs/stfd a 0xCC008000).
void tuna_gx_pipe_u8(uint8_t v);
void tuna_gx_pipe_u16(uint16_t v);
void tuna_gx_pipe_u32(uint32_t v);
void tuna_gx_pipe_f32(float v);
void tuna_gx_pipe_bytes(const uint8_t* data, size_t n);

// Procesa lo acumulado (GXFlush, draw done, lectura de estado...).
void tuna_gx_flush(void);

// Retrace con un XFB nuevo (VIFlush + VI): cierra el cuadro si hace falta.
void tuna_gx_end_frame(void);

// Interrupciones del pixel engine hacia el runtime (draw done / tokens).
enum { TUNA_GX_IRQ_PE_TOKEN = 0, TUNA_GX_IRQ_PE_FINISH = 1 };
void tuna_gx_set_irq_callback(void (*callback)(int irq));

// Valor del último token del PE (GXReadDrawSync).
uint16_t tuna_gx_pe_token(void);

// Estadísticas del cuadro en grabación.
uint64_t tuna_gx_recording_frame(void);

#ifdef __cplusplus
}
#endif
