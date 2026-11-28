// Tuna GX: el write-gather pipe y la API pública (tuna_gx.h).
//
// Los bytes que el juego recompilado escribe en 0xCC008000 se acumulan en un
// búfer (como hacía gx_fifo.cpp en GalaxyQuest) y gpu::process los consume en
// los puntos de sincronización: GXFlush, draw done, lecturas de estado, búfer
// lleno o fin de cuadro.
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "gpu.h"
#include "port/gx_fifo.h"
#include "port/heap_routing.h"
#include "port/port.h"
#include "tuna_gx.h"

extern "C" {
uint8_t* __PortGXFifoPtr;
uint8_t* __PortGXFifoLimit;
volatile uint32_t __PortGXPERegs[0x400];
void port_gx_use_recorder_backend(void);
void port_gx_recorder_end_frame(void);
uint64_t port_gx_recording_frame(void);
}

namespace {
constexpr size_t kStagingSize = 16u << 20;
constexpr size_t kSlack = 64;
uint8_t* sStaging;
bool sInFlush;
}  // namespace

extern "C" void __PortGXFifoFlush(void) {
    if (!sStaging || sInFlush) return;
    sInFlush = true;
    size_t len = (size_t)(__PortGXFifoPtr - sStaging);
    PortHostAllocScope hostAlloc;
    int64_t t0 = port_host_time_ns();
    size_t used = gpu::process(sStaging, len, false);
    port_perf_record(port_host_time_ns() - t0);
    size_t left = len - used;
    if (left) memmove(sStaging, sStaging + used, left);
    __PortGXFifoPtr = sStaging + left;
    sInFlush = false;
}

extern "C" void __PortGXFifoOverflow(void) {
    size_t before = (size_t)(__PortGXFifoPtr - sStaging);
    __PortGXFifoFlush();
    if ((size_t)(__PortGXFifoPtr - sStaging) >= before) {
        port_fatal("gx: un comando más grande que la FIFO de %zu MB", kStagingSize >> 20);
    }
}

extern "C" void tuna_gx_init(void) {
    if (sStaging) return;
    sStaging = (uint8_t*)port_host_alloc(kStagingSize, 64);
    __PortGXFifoPtr = sStaging;
    __PortGXFifoLimit = sStaging + kStagingSize - kSlack;
    gpu::gArraysBigEndian = true;  // memoria del invitado: big-endian
    port_gx_use_recorder_backend();
}

extern "C" void tuna_gx_pipe_u8(uint8_t v) { __PortGXFifo_u8(v); }
extern "C" void tuna_gx_pipe_u16(uint16_t v) { __PortGXFifo_u16(v); }
extern "C" void tuna_gx_pipe_u32(uint32_t v) { __PortGXFifo_u32(v); }
extern "C" void tuna_gx_pipe_f32(float v) { __PortGXFifo_f32(v); }
extern "C" void tuna_gx_pipe_bytes(const uint8_t* data, size_t n) {
    for (size_t i = 0; i < n; i++) __PortGXFifo_u8(data[i]);
}

extern "C" void tuna_gx_flush(void) { __PortGXFifoFlush(); }

extern "C" void tuna_gx_end_frame(void) {
    __PortGXFifoFlush();
    port_gx_recorder_end_frame();
}

extern "C" uint16_t tuna_gx_pe_token(void) { return ((volatile uint16_t*)__PortGXPERegs)[7]; }

extern "C" uint64_t tuna_gx_recording_frame(void) { return port_gx_recording_frame(); }
