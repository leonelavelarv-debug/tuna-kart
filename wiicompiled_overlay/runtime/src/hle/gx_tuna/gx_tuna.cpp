// Tuna Kart: la capa GX del runtime de WiiCompiled sin Aurora.
//
// 0.4.1: GXInit es el del juego; los registros CP/PE/PI/MEM tienen copia en
// memoria (TunaGx_MmioRead/Write).
//
// Con Aurora, WiiCompiled sobrescribía cada función GX del SDK para llamar a
// la API "a nivel de código" de Aurora (hle/gx, ~340 sobrescrituras, 206 de
// ellas paradas fatales). La GPU de Tuna entiende los registros de la GPU de
// la Wii, así que aquí solo queda lo que toca hardware que el runtime no
// emula: el inicio del SDK, la FIFO de la CPU, las listas de display, draw
// done y los registros de estado. Todo lo demás lo hace el SDK original del
// juego (recompilado), que escribe el write-gather pipe; esos bytes llegan a
// GX_HLE_FIFO_Write* (memory.cpp) y de ahí a tuna_gx.
//
// Las direcciones son las del PAL (MKW_GADDR las lleva a la región del disco).
#include <atomic>
#include <cstring>

#include "guest_abi/cpu_context.h"
#include "guest_abi/guest_region.h"
#include "guest_flat_memory.h"
#include "guest_function_imports.h"
#include "guest_interrupt_context.h"
#include "hle_stubs.h"
#include "memory.h"
#include "runtime_log.h"
#include "tuna_gx.h"

void TunaGx_AfterFlush();
extern "C" void GX__FinishInterruptHandler_8016ed94();

extern "C" uint32_t __OSSetInterruptHandler_801a65f8_hle(uint32_t interrupt, uint32_t handler);
extern "C" uint32_t __OSUnmaskInterrupts_801a69bc_hle(uint32_t mask);
extern "C" uint32_t OS__GetCurrentThread_801a98b0_hle();
extern "C" int32_t OS__DisableInterrupts_801a65ac();
extern "C" int32_t OS__RestoreInterrupts_801a65d4(int32_t level);

namespace {

const uint32_t kGXDataPtrAddr = MKW_GADDR(803886C8);
const uint32_t kDlFifoAddr = MKW_GADDR(80344090);
const uint32_t kDlWritePtrAddr = MKW_GADDR(803440A4);
const uint32_t kDlCountAddr = MKW_GADDR(803440AC);
constexpr uint32_t kDlWrapFlagOffset = 0x20;
const uint32_t kGxDrawDoneFlagAddr = MKW_GADDR(803867d8);

// ------------------------------------------------- draw done del juego --
// El callback de GXSetDrawDoneCallback (EGG: el que pasa el XFB copiado al VI)
// lo llama, en la consola, la interrupción "finish" del PE. Aquí se guarda y
// se llama en GXDrawDone y cuando Tuna procesa un draw done no bloqueante
// (BP 0x45, GXSetDrawDone), en contexto de interrupción.
std::atomic<uint32_t> sDrawDoneCb{0};
std::atomic<bool> sFinishPending{false};

// Diagnóstico: las primeras veces de cada evento van al log.
std::atomic<int> sLogCopyDisp{0}, sLogSetCb{0}, sLogCb{0};
constexpr int kLogFirst = 6;

void onTunaIrq(int irq) {
    if (irq == TUNA_GX_IRQ_PE_FINISH) sFinishPending.store(true);
}

// ------------------------------------------------------------ memoria --
bool sMemoryBound = false;

void bindMemory() {
    if (sMemoryBound) return;
    uint8_t* mem1 = static_cast<uint8_t*>(Memory::GetPointer(0x80000000u, 0x01800000u));
    uint8_t* mem2 = static_cast<uint8_t*>(Memory::GetPointer(0x90000000u, 0x04000000u));
    tuna_gx_set_memory(mem1, 0x01800000u, mem2, 0x04000000u);
    tuna_gx_init();
    tuna_gx_set_irq_callback(&onTunaIrq);
    sMemoryBound = true;
    RT_LOGF(RT_TAG_GX, "tuna-gx: MEM1 %p, MEM2 %p\n", static_cast<void*>(mem1), static_cast<void*>(mem2));
}

// ---------------------------------------------------- listas de display --
// Entre GXBeginDisplayList y GXEndDisplayList la FIFO de la CPU apunta al
// búfer de la lista: los bytes van a memoria del invitado, no a la GPU.
struct DisplayList {
    uint32_t base = 0, size = 0, writePtr = 0, count = 0;
    bool active = false;
} sDl;

void dlWrite(uint32_t val, uint32_t sizeBytes) {
    if (!sDl.active || !sDl.writePtr) return;
    try {
        switch (sizeBytes) {
        case 1: Memory::Write8(sDl.writePtr, static_cast<uint8_t>(val)); break;
        case 2: Memory::Write16(sDl.writePtr, static_cast<uint16_t>(val)); break;
        default: Memory::Write32(sDl.writePtr, val); sizeBytes = 4; break;
        }
        uint32_t next = sDl.writePtr + sizeBytes;
        const uint32_t end = sDl.base + sDl.size;
        if (next > end) {
            Memory::Write8(kDlFifoAddr + kDlWrapFlagOffset, 1);  // la lista no cupo
            next = sDl.base + (next - end);
        }
        sDl.writePtr = next;
        sDl.count += sizeBytes;
    } catch (const Memory::AccessViolation&) {
    }
}

void pipeWrite(uint32_t val, uint32_t sizeBytes) {
    if (sDl.active) {
        dlWrite(val, sizeBytes);
        return;
    }
    if (!sMemoryBound) bindMemory();
    switch (sizeBytes) {
    case 1: tuna_gx_pipe_u8(static_cast<uint8_t>(val)); break;
    case 2: tuna_gx_pipe_u16(static_cast<uint16_t>(val)); break;
    default: tuna_gx_pipe_u32(val); break;
    }
}

uint32_t gxData() {
    try {
        return Memory::Read32(kGXDataPtrAddr);
    } catch (const Memory::AccessViolation&) {
        return 0;
    }
}

}  // namespace

// ----------------------------------------------------- write-gather pipe --
extern "C" void GX_HLE_FIFO_Write8(uint8_t val) { pipeWrite(val, 1); }
extern "C" void GX_HLE_FIFO_Write16(uint16_t val) { pipeWrite(val, 2); }
extern "C" void GX_HLE_FIFO_Write32(uint32_t val) { pipeWrite(val, 4); }
extern "C" void GX_HLE_FIFO_WriteFloat(float val) {
    uint32_t raw;
    std::memcpy(&raw, &val, 4);
    pipeWrite(raw, 4);
}
extern "C" void GX_HLE_FIFO_WriteBurst(const uint8_t* data, uint32_t sizeBytes) {
    for (uint32_t i = 0; i < sizeBytes; i++) pipeWrite(data[i], 1);
}

// ---------------------------------------------------------------- inicio --
// GXInit (el del juego) llama a esto: aquí Tuna se engancha a la memoria.
extern "C" void __GX__FifoInit_8016d180() {
    bindMemory();
    sDl = DisplayList{};
    TunaGx_AfterFlush();  // registros de la GPU: CP en reposo desde el inicio
    RT_LOGF(RT_TAG_GX, "tuna-gx: GXInit del juego; los comandos GX van a Tuna (registros en %p)\n",
            static_cast<void*>(GuestFlat::RawPointer(0xCC000000u)));
    const uint32_t kCpuFifoObjAddr = MKW_GADDR(80343de4);
    const uint32_t kGpFifoObjAddr = MKW_GADDR(80343dc0);
    try {
        Memory::Write32(MKW_GADDR(803867c4), OS__GetCurrentThread_801a98b0_hle());
        Memory::Write32(MKW_GADDR(803867c0), 0);
        for (uint32_t o = 0; o < 0x24; o += 4) {
            Memory::Write32(kCpuFifoObjAddr + o, 0);
            Memory::Write32(kGpFifoObjAddr + o, 0);
        }
        Memory::Write8(MKW_GADDR(803867b0), 0);
        Memory::Write8(MKW_GADDR(803867b1), 0);
    } catch (const Memory::AccessViolation&) {
    }
}
PPC_NATIVE_OVERRIDE_VOID(8016d180, __GX__FifoInit_8016d180, (), ());

// El SDK registra sus manejadores de interrupción del PE; draw done se
// resuelve en GXDrawDone (más abajo) y los tokens no se entregan (igual que
// en WiiCompiled), así que no hace falta engancharlos al OS del runtime.
extern "C" void __GX__PEInit_8016ee14() {
    try {
        Memory::Write32(MKW_GADDR(803867d0), 0);
        if (uint32_t gd = gxData()) Memory::Write16(gd + 0x0Au, static_cast<uint16_t>(Memory::Read16(gd + 0x0Au) | 0x000Fu));
    } catch (const Memory::AccessViolation&) {
    }
}
PPC_NATIVE_OVERRIDE_VOID(8016ee14, __GX__PEInit_8016ee14, (), ());

// Registros de PI/CP/PE del SDK: no existen en el runtime. La FIFO de la CPU
// es el write-gather pipe (siempre enlazado a Tuna) salvo dentro de una lista.
extern "C" void GX__InitFifoBase_8016c7c8(uint32_t, uint32_t, uint32_t) {}
PPC_NATIVE_OVERRIDE_VOID(8016c7c8, GX__InitFifoBase_8016c7c8, (uint32_t fa, uint32_t ba, uint32_t s), (fa, ba, s));
extern "C" void GX__SetCPUFifo_8016c94c(uint32_t) {}
PPC_NATIVE_OVERRIDE_VOID(8016c94c, GX__SetCPUFifo_8016c94c, (uint32_t fa), (fa));
extern "C" void GX__SetGPFifo_8016cb2c(uint32_t) {}
PPC_NATIVE_OVERRIDE_VOID(8016cb2c, GX__SetGPFifo_8016cb2c, (uint32_t fa), (fa));
extern "C" void __GX__SaveFifo_8016cdbc(uint32_t) {}
PPC_NATIVE_OVERRIDE_VOID(8016cdbc, __GX__SaveFifo_8016cdbc, (uint32_t fa), (fa));
extern "C" void GX__GetCPUFifo_8016cf10(uint32_t) {}
PPC_NATIVE_OVERRIDE_VOID(8016cf10, GX__GetCPUFifo_8016cf10, (uint32_t fa), (fa));
extern "C" void __GX__InitRevisionBits_8016b720() {}
PPC_NATIVE_OVERRIDE_VOID(8016b720, __GX__InitRevisionBits_8016b720, (), ());
extern "C" void GX__ResetWriteGatherPipe_8016e6b0() {}
PPC_NATIVE_OVERRIDE_VOID(8016e6b0, GX__ResetWriteGatherPipe_8016e6b0, (), ());

// GXInit: corre el del juego (traducido). Hasta la 0.4.0 aquí había una
// versión propia que dejaba en cero las regiones de TMEM y los callbacks de
// región de textura/TLUT (__GXDefaultTexRegionCallback): GXLoadTexObj llamaba
// a 0x0 en la pantalla de advertencia. El original lo deja todo como el SDK y
// manda su estado inicial por la FIFO (__GXInitGX); sus accesos a los
// registros de la GPU los atiende TunaGx_MmioRead/Write (abajo).

// ------------------------------------------- registros CP/PE/PI/MEM --
// El SDK GX lee y escribe registros de hardware (CP 0xCC000000, PE
// 0xCC001000, PI 0xCC003000, MEM 0xCC004000): métricas, Poke*, estado de la
// FIFO. La GPU real es Tuna, así que basta guardar sus valores. Viven en las
// páginas 0xCC000000-0xCC004FFF de la memoria plana (guest_flat_memory.cpp
// las abre de lectura y escritura), en big-endian como en la Wii: el código
// traducido las lee directo. Las escrituras llegan aquí por memory.cpp. Sin
// memoria plana, un búfer propio hace lo mismo por TunaGx_MmioRead.
// Valores que no son "lo último escrito": el estado del CP (siempre en
// reposo: Tuna procesa la FIFO al vaciarla) y el token del PE (Tuna).
namespace {
constexpr uint32_t kGxRegBase = 0xCC000000u;
constexpr uint32_t kGxRegSize = 0x5000u;
uint8_t sGxRegsFallback[kGxRegSize];

bool isGxReg(uint32_t addr) {
    const uint32_t block = addr & 0xFFFFF000u;
    return block == 0xCC000000u || block == 0xCC001000u || block == 0xCC003000u || block == 0xCC004000u;
}

uint8_t* gxRegs() {
    static uint8_t* regs = [] {
        uint8_t* flat = GuestFlat::RawPointer(kGxRegBase);
        return flat ? flat : sGxRegsFallback;
    }();
    return regs;
}

void put16(uint32_t off, uint16_t v) {
    uint8_t* r = gxRegs();
    r[off] = static_cast<uint8_t>(v >> 8);
    r[off + 1] = static_cast<uint8_t>(v);
}

uint16_t get16(uint32_t off) {
    const uint8_t* r = gxRegs();
    return static_cast<uint16_t>((r[off] << 8) | r[off + 1]);
}

// Lo calculado: CP en reposo para lectura y comandos, sin desbordes; el
// token del PE que dejó la última vez que Tuna vació la FIFO.
void refreshGxRegs() {
    put16(0x0000u, static_cast<uint16_t>((get16(0x0000u) & ~0x0003u) | 0x000Cu));
    put16(0x100Eu, tuna_gx_pe_token());
}
}  // namespace

extern "C" bool TunaGx_MmioRead(uint32_t addr, uint32_t size, uint32_t* value) {
    if (!isGxReg(addr)) return false;
    refreshGxRegs();
    const uint32_t off = addr - kGxRegBase;
    const uint8_t* r = gxRegs();
    if (size == 4) {
        *value = (static_cast<uint32_t>(get16(off & ~3u)) << 16) | get16((off & ~3u) + 2);
    } else if (size == 2) {
        *value = get16(off & ~1u);
    } else {
        *value = r[off];
    }
    return true;
}

extern "C" bool TunaGx_MmioWrite(uint32_t addr, uint32_t size, uint32_t value) {
    if (!isGxReg(addr)) return false;
    const uint32_t off = addr - kGxRegBase;
    if (size == 4) {
        put16(off & ~3u, static_cast<uint16_t>(value >> 16));
        put16((off & ~3u) + 2, static_cast<uint16_t>(value));
    } else if (size == 2) {
        put16(off & ~1u, static_cast<uint16_t>(value));
    } else {
        gxRegs()[off] = static_cast<uint8_t>(value);
    }
    refreshGxRegs();
    return true;
}

// Después de cada vaciado de la FIFO (el token del PE puede haber cambiado).
void TunaGx_AfterFlush() {
    refreshGxRegs();
}

// --------------------------------------------------- listas de display --
namespace {
// __GXSetDirtyState del SDK (traducido): manda por la FIFO el estado que el
// SDK marcó como pendiente. Se llama con una copia del contexto para no
// pisar los registros de quien nos llamó.
void setDirtyState(CpuContext* ctx) {
    CpuContext call = *ctx;
    CpuContextScope scope(&call);
    MKW_GUEST_FUNC(8016ee78)(&call);
}
}  // namespace

extern "C" void GX__BeginDisplayList_80172e00(CpuContext* ctx) {
    const uint32_t la = static_cast<uint32_t>(ctx->gpr[3]);
    const uint32_t s = static_cast<uint32_t>(ctx->gpr[4]);
    try {
        uint32_t gd = gxData();
        if (!gd) return;
        if (Memory::Read32(gd + 0x5FCu)) setDirtyState(ctx);
        tuna_gx_flush();  // lo anterior a la lista va a la GPU primero
        if (Memory::Read8(gd + 0x5F9u))
            std::memcpy(Memory::GetPointer(MKW_GADDR(80344110), 0x600), Memory::GetPointer(gd, 0x600), 0x600);
        Memory::Write32(MKW_GADDR(80344094), la + s - 4u);
        Memory::Write32(MKW_GADDR(803440AC), 0);
        Memory::Write32(MKW_GADDR(80344090), la);
        Memory::Write32(MKW_GADDR(80344098), s);
        Memory::Write32(MKW_GADDR(803440A4), la);
        Memory::Write32(MKW_GADDR(803440A8), la);
        Memory::Write8(kDlFifoAddr + kDlWrapFlagOffset, 0);
        Memory::Write8(gd + 0x5F8u, 1u);
        sDl = DisplayList{la, s, la, 0, la != 0 && s != 0};
    } catch (const Memory::AccessViolation&) {
    }
}
PPC_NATIVE_OVERRIDE_VOID(80172e00, GX__BeginDisplayList_80172e00, (CpuContext* ctx), (ctx));

extern "C" uint32_t GX__EndDisplayList_80172eb4() {
    uint32_t result = 0;
    try {
        const uint8_t wrapped = Memory::Read8(kDlFifoAddr + kDlWrapFlagOffset);
        if (sDl.active) {
            Memory::Write32(kDlWritePtrAddr, sDl.writePtr);
            Memory::Write32(kDlCountAddr, sDl.count);
        }
        if (uint32_t gd = gxData()) {
            if (Memory::Read8(gd + 0x5F9u) != 0) {
                const int32_t level = OS__DisableInterrupts_801a65ac();
                const uint32_t savedWord8 = Memory::Read32(gd + 0x08u);
                std::memcpy(Memory::GetPointer(gd, 0x600), Memory::GetPointer(MKW_GADDR(80344110), 0x600), 0x600);
                Memory::Write32(gd + 0x08u, savedWord8);
                OS__RestoreInterrupts_801a65d4(level);
            }
            Memory::Write8(gd + 0x5F8u, 0);
        }
        result = wrapped == 0 ? Memory::Read32(kDlCountAddr) : 0;
    } catch (const Memory::AccessViolation&) {
    }
    sDl.active = false;
    return result;
}
PPC_NATIVE_OVERRIDE(80172EB4, GX__EndDisplayList_80172eb4, uint32_t, (), ());

// ------------------------------------------------------- sincronización --
extern "C" void GX__Flush_8016e654() {
    if (!sDl.active) {
        tuna_gx_flush();
        TunaGx_AfterFlush();
        // Un GXSetDrawDone (no bloqueante) que Tuna ya procesó: su
        // interrupción, si el juego las tiene habilitadas.
        if (sFinishPending.load() && OS_HLE_InterruptsEnabled()) {
            GX__FinishInterruptHandler_8016ed94();
        }
    }
}
PPC_NATIVE_OVERRIDE_VOID(8016e654, GX__Flush_8016e654, (), ());

extern "C" void GX__FinishInterruptHandler_8016ed94() {
    sFinishPending.store(false);
    try {
        if (uint32_t gd = gxData()) Memory::Write16(gd + 0x0Au, static_cast<uint16_t>(Memory::Read16(gd + 0x0Au) | 0x0008u));
        Memory::Write8(kGxDrawDoneFlagAddr, 1);
    } catch (const Memory::AccessViolation&) {
    }
    // Como __GXFinishInterruptHandler del SDK: el callback del juego.
    if (const uint32_t cb = sDrawDoneCb.load()) {
        if (sLogCb.fetch_add(1) < kLogFirst) RT_LOGF(RT_TAG_GX, "tuna-gx: callback de draw done 0x%08X\n", cb);
        GuestInterruptCallbackContext interrupt;
        InvokeIndirectCpu(cb, interrupt.get());
    }
}
PPC_NATIVE_OVERRIDE_VOID(8016ed94, GX__FinishInterruptHandler_8016ed94, (), ());

// La GPU de Tuna procesa la FIFO en el hilo que la vacía: al volver de
// tuna_gx_flush ya "terminó de dibujar".
extern "C" void GX__DrawDone_8016eab0() {
    try {
        Memory::Write8(kGxDrawDoneFlagAddr, 0);
    } catch (const Memory::AccessViolation&) {
    }
    tuna_gx_flush();
    TunaGx_AfterFlush();
    GX__FinishInterruptHandler_8016ed94();
}
PPC_NATIVE_OVERRIDE_VOID(8016eab0, GX__DrawDone_8016eab0, (), ());

// Tokens: como en WiiCompiled, sin interrupción (nadie del juego la espera).
extern "C" void GX__SetDrawSync_8016e9fc(CpuContext* ctx) {
    try {
        if (uint32_t gd = gxData()) {
            if (Memory::Read32(gd + 0x5FCu)) setDirtyState(ctx);
            Memory::Write16(gd + 2, 0);
        }
    } catch (const Memory::AccessViolation&) {
    }
}
PPC_NATIVE_OVERRIDE_VOID(8016e9fc, GX__SetDrawSync_8016e9fc, (CpuContext* ctx), (ctx));

// ------------------------------------------------------ copia a pantalla --
// GXCopyDisp: corre el del juego (su copia EFB->XFB entra a la FIFO; Tuna
// corta ahí el cuadro grabado) y después hace lo que hacía la sobrescritura
// de WiiCompiled: avisa al VI cuál XFB quedó listo, cierra el cuadro y espera
// al siguiente retrace si en este no pasó ninguno. Sin el aviso, el
// administrador de XFB de EGG nunca ve mostrado el búfer copiado, se queda
// sin XFB libre y el juego dibuja sin volver a copiar (0.4.2: cuadros de
// 53 000 draws cortados a los 16 MB).
extern "C" void GX__CopyDisp_8016fc38(CpuContext* ctx) {
    const uint32_t xfb = static_cast<uint32_t>(ctx->gpr[3]);
    if (sLogCopyDisp.fetch_add(1) < kLogFirst) {
        RT_LOGF(RT_TAG_GX, "tuna-gx: GXCopyDisp -> XFB 0x%08X (cuadro grabado %llu)\n", xfb,
                static_cast<unsigned long long>(tuna_gx_recording_frame()));
    }
    MKW_GUEST_NEXT(8016fc38)(ctx);
    if (!sDl.active) {
        VI_HLE_SetXfbReady(xfb);
        VI_HLE_PresentFrame(/*presentedXfb=*/true, /*paceToRetrace=*/true);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8016FC38, GX__CopyDisp_8016fc38, "GX__CopyDisp_8016fc38");

// GXSetDrawDoneCallback: el callback queda aquí (lo llama
// GX__FinishInterruptHandler); devuelve el anterior, como el SDK.
extern "C" uint32_t GX__SetDrawDoneCallback_8016ed50(uint32_t cb) {
    if (sLogSetCb.fetch_add(1) < kLogFirst) RT_LOGF(RT_TAG_GX, "tuna-gx: GXSetDrawDoneCallback(0x%08X)\n", cb);
    return sDrawDoneCb.exchange(cb);
}
PPC_NATIVE_OVERRIDE(8016ed50, GX__SetDrawDoneCallback_8016ed50, uint32_t, (uint32_t cb), (cb));
