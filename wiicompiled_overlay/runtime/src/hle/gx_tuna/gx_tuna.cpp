// Tuna Kart: la capa GX del runtime de WiiCompiled sin Aurora.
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
#include <cstring>

#include "guest_abi/cpu_context.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "hle_stubs.h"
#include "memory.h"
#include "runtime_log.h"
#include "tuna_gx.h"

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

// ------------------------------------------------------------ memoria --
bool sMemoryBound = false;

void bindMemory() {
    if (sMemoryBound) return;
    uint8_t* mem1 = static_cast<uint8_t*>(Memory::GetPointer(0x80000000u, 0x01800000u));
    uint8_t* mem2 = static_cast<uint8_t*>(Memory::GetPointer(0x90000000u, 0x04000000u));
    tuna_gx_set_memory(mem1, 0x01800000u, mem2, 0x04000000u);
    tuna_gx_init();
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
extern "C" void __GX__FifoInit_8016d180() {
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

// GXInit: el estado del SDK en memoria del invitado como lo deja el original,
// sin tocar registros de hardware; después el SDK manda su estado inicial por
// la FIFO como siempre.
extern "C" uint32_t GX__Init_8016b850(uint32_t fifoBase, uint32_t fifoSize) {
    const uint32_t kFifoObjAddr = MKW_GADDR(80343740);
    const uint32_t kGXDataAddr = MKW_GADDR(803437C0);
    bindMemory();
    try {
        for (uint32_t o = 0; o < 0x600u; o += 4) Memory::Write32(kGXDataAddr + o, 0);
        Memory::Write8(kGXDataAddr + 0x5f8, 0);
        Memory::Write8(kGXDataAddr + 0x5f9, 1);
        Memory::Write8(kGXDataAddr + 0x5fa, 1);
        Memory::Write32(kGXDataPtrAddr, kGXDataAddr);
        sDl = DisplayList{};
    } catch (const Memory::AccessViolation& e) {
        RT_LOGF(RT_TAG_GX, "tuna-gx: GXInit no pudo escribir GXData: %s\n", e.what());
    }
    __GX__FifoInit_8016d180();
    __GX__PEInit_8016ee14();
    try {
        if (uint32_t gd = gxData()) {
            Memory::Write32(gd + 0x254, 0);
            Memory::Write32(gd + 0x174, 0x0f0000ff);
            Memory::Write32(gd + 0x7c, 0x22000000);
            Memory::Write32(gd + 0x170, 0x27000000);
            const uint32_t baseRegs[] = {0x30, 0x38};
            for (int i = 0; i < 2; ++i) {
                uint32_t r = baseRegs[i];
                Memory::Write32(gd + 0x108 + i * 0x10, r << 24);
                Memory::Write32(gd + 0x128 + i * 0x10, (r + 1) << 24);
                Memory::Write32(gd + 0x10c + i * 0x10, (r + 2) << 24);
                Memory::Write32(gd + 0x12c + i * 0x10, (r + 3) << 24);
                Memory::Write32(gd + 0x110 + i * 0x10, (r + 4) << 24);
                Memory::Write32(gd + 0x130 + i * 0x10, (r + 5) << 24);
                Memory::Write32(gd + 0x114 + i * 0x10, (r + 6) << 24);
                Memory::Write32(gd + 0x134 + i * 0x10, (r + 7) << 24);
            }
        }
    } catch (const Memory::AccessViolation&) {
    }
    RT_LOGF(RT_TAG_GX, "tuna-gx: GXInit (FIFO del juego 0x%08X, %u bytes; los comandos van a Tuna)\n", fifoBase, fifoSize);
    return kFifoObjAddr;
}
PPC_NATIVE_OVERRIDE(8016b850, GX__Init_8016b850, uint32_t, (uint32_t fifoBase, uint32_t fifoSize), (fifoBase, fifoSize));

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
    if (!sDl.active) tuna_gx_flush();
}
PPC_NATIVE_OVERRIDE_VOID(8016e654, GX__Flush_8016e654, (), ());

extern "C" void GX__FinishInterruptHandler_8016ed94() {
    try {
        if (uint32_t gd = gxData()) Memory::Write16(gd + 0x0Au, static_cast<uint16_t>(Memory::Read16(gd + 0x0Au) | 0x0008u));
        Memory::Write8(kGxDrawDoneFlagAddr, 1);
    } catch (const Memory::AccessViolation&) {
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
