// Tuna GX: lo poco que la GPU de Tuna necesita de la plataforma (port.h),
// implementado sobre la memoria y los servicios del runtime de WiiCompiled.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <atomic>

#include "port/heap_routing.h"
#include "port/port.h"
#include "tuna_gx.h"

namespace {
uint8_t* sMem1;
uint32_t sMem1Size;
uint8_t* sMem2;
uint32_t sMem2Size;
std::atomic<void (*)(int)> sIrqCallback{nullptr};
PortIrqHandler sIrqHandlers[16];
uint8_t sNullPage[64];  // lecturas fuera de la memoria: ceros, nunca un cierre
}  // namespace

extern "C" void tuna_gx_set_memory(uint8_t* mem1, uint32_t mem1Size, uint8_t* mem2, uint32_t mem2Size) {
    sMem1 = mem1;
    sMem1Size = mem1Size;
    sMem2 = mem2;
    sMem2Size = mem2Size;
}

extern "C" void tuna_gx_set_irq_callback(void (*callback)(int irq)) { sIrqCallback.store(callback); }

extern "C" void* port_phys_to_host(uint32_t phys) {
    phys &= 0x1FFFFFFFu;
    if (phys < sMem1Size) return sMem1 + phys;
    if (phys >= 0x10000000u && phys - 0x10000000u < sMem2Size) return sMem2 + (phys - 0x10000000u);
    static std::atomic<int> warned{0};
    if (warned.fetch_add(1) < 8) port_log("gx: dirección física %08x fuera de MEM1/MEM2", phys);
    memset(sNullPage, 0, sizeof(sNullPage));
    return sNullPage;
}

extern "C" uint32_t port_host_to_phys(const void* p) {
    const uint8_t* b = (const uint8_t*)p;
    if (sMem1 && b >= sMem1 && b < sMem1 + sMem1Size) return (uint32_t)(b - sMem1);
    if (sMem2 && b >= sMem2 && b < sMem2 + sMem2Size) return 0x10000000u + (uint32_t)(b - sMem2);
    return 0;
}

extern "C" void port_log(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("[tuna-gx] ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

extern "C" void port_fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("[tuna-gx] FATAL: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    abort();
}

extern "C" void* port_host_alloc(size_t size, int alignArg) {
    size_t align = alignArg > 0 ? (size_t)alignArg : sizeof(void*);
    void* p = nullptr;
    if (align < sizeof(void*)) align = sizeof(void*);
    if (posix_memalign(&p, align, size) != 0) port_fatal("sin memoria (%zu bytes)", size);
    return p;
}

// GalaxyQuest enrutaba las asignaciones del juego a su montón; aquí todo es
// del host.
extern "C" void port_host_alloc_scope_enter(void) {}
extern "C" void port_host_alloc_scope_leave(void) {}

extern "C" int64_t port_host_time_ns(void) {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

extern "C" void port_irq_set_handler(int irq, PortIrqHandler handler) {
    if (irq >= 0 && irq < 16) sIrqHandlers[irq] = handler;
}

// Draw done y tokens del pixel engine: al runtime (sus interrupciones de OS).
extern "C" void port_irq_raise(int irq) {
    void (*cb)(int) = sIrqCallback.load();
    if (irq == PORT_IRQ_PE_FINISH) {
        if (cb) cb(TUNA_GX_IRQ_PE_FINISH);
    } else if (irq == PORT_IRQ_PE_TOKEN) {
        if (cb) cb(TUNA_GX_IRQ_PE_TOKEN);
    } else if (irq >= 0 && irq < 16 && sIrqHandlers[irq]) {
        sIrqHandlers[irq]();
    }
}

extern "C" void port_perf_record(int64_t) {}
extern "C" void port_perf_prepare(int64_t) {}
extern "C" void port_headless_write_png(const char*, int, int, const void*) {}
