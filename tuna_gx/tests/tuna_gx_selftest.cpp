// Prueba de Tuna GX sin GPU: un flujo de comandos GX escrito a mano (como lo
// escribiría el SDK del juego en el write-gather pipe) pasa por la API de
// tuna_gx y tiene que salir como un cuadro grabado con sus draws.
//
// Cubre lo que cambia respecto a GalaxyQuest: la memoria del invitado en
// cualquier parte del host (tuna_gx_set_memory) y los arreglos indexados en
// big-endian (gArraysBigEndian).
#include <stdio.h>
#include <string.h>

#include <vector>

#include "gx_record.h"
#include "tuna_gx.h"

namespace {
int sFails = 0;
#define CHECK(cond, ...)                         \
    do {                                         \
        if (!(cond)) {                           \
            sFails++;                            \
            fprintf(stderr, "FALLA: " __VA_ARGS__); \
            fputc('\n', stderr);                 \
        }                                        \
    } while (0)

void cp(uint8_t reg, uint32_t v) {
    tuna_gx_pipe_u8(0x08);
    tuna_gx_pipe_u8(reg);
    tuna_gx_pipe_u32(v);
}
void bp(uint8_t reg, uint32_t v) {
    tuna_gx_pipe_u8(0x61);
    tuna_gx_pipe_u32((uint32_t)reg << 24 | (v & 0xFFFFFF));
}
void xf(uint16_t addr, const std::vector<float>& vals) {
    tuna_gx_pipe_u8(0x10);
    tuna_gx_pipe_u32((uint32_t)(vals.size() - 1) << 16 | addr);
    for (float f : vals) tuna_gx_pipe_f32(f);
}
void putBE32(uint8_t* p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}
uint32_t bits(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
int sIrqs[2];
void onIrq(int irq) { sIrqs[irq & 1]++; }
}  // namespace

int main() {
    // Memoria del invitado en búferes cualesquiera (no en 0x80000000).
    std::vector<uint8_t> mem1(24u << 20), mem2(64u << 20);
    tuna_gx_set_memory(mem1.data(), (uint32_t)mem1.size(), mem2.data(), (uint32_t)mem2.size());
    tuna_gx_set_irq_callback(onIrq);
    tuna_gx_init();

    // Arreglo de posiciones en MEM2 (0x90100000), big-endian como en la Wii.
    const float tri[9] = {0, 1, 0, -1, -1, 0, 1, -1, 0};
    for (int i = 0; i < 9; i++) putBE32(&mem2[0x100000 + i * 4], bits(tri[i]));

    // Matriz de posición 0 (identidad) y proyección ortográfica.
    xf(0x0000, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0});
    xf(0x1020, {1, 0, 1, 0, -1, 0, 0});
    // Formato 0: posición xyz f32, color RGBA8.
    cp(0x70, 1u | 4u << 1 | 1u << 13 | 5u << 14);
    // Dibujo 1: posición directa + color directo.
    cp(0x50, 1u << 9 | 1u << 13);
    cp(0x60, 0);
    bp(0x00, 1u << 4);  // genmode: 1 color, 1 etapa TEV
    tuna_gx_pipe_u8(0x90);  // triángulos, formato 0
    tuna_gx_pipe_u16(3);
    for (int v = 0; v < 3; v++) {
        for (int k = 0; k < 3; k++) tuna_gx_pipe_f32(tri[v * 3 + k] * 0.5f);
        tuna_gx_pipe_u32(0xFF8000FFu);
    }
    // Dibujo 2: posición indexada (8 bits) desde el arreglo big-endian.
    cp(0xA0, 0x10100000u);  // base física del arreglo 0
    cp(0xB0, 12);           // stride
    cp(0x50, 2u << 9 | 1u << 13);
    tuna_gx_pipe_u8(0x90);
    tuna_gx_pipe_u16(3);
    for (int v = 0; v < 3; v++) {
        tuna_gx_pipe_u8((uint8_t)v);
        tuna_gx_pipe_u32(0x00FF00FFu);
    }
    // Draw done: el PE avisa al runtime.
    bp(0x45, 2);
    // Copia del EFB al XFB (0x80200000): cierra el cuadro.
    bp(0x49, 0);
    bp(0x4A, (639u) | (455u << 10));
    bp(0x4B, 0x00200000u >> 5);
    bp(0x4D, 640 * 2 / 32);
    bp(0x52, 1u << 14);
    tuna_gx_end_frame();

    auto frame = gpu::frameQueue().latest();
    CHECK(frame, "no se publicó ningún cuadro");
    if (frame) {
        printf("cuadro %llu: %u draws, %zu palabras de comandos, %zu de vértices, %u copias a XFB\n",
               (unsigned long long)frame->number, frame->draws, frame->cmds.size(), frame->verts.size(), frame->xfbCopies);
        CHECK(frame->draws == 2, "se esperaban 2 draws, hay %u", frame->draws);
        CHECK(frame->xfbCopies == 1, "se esperaba 1 copia a XFB, hay %u", frame->xfbCopies);
        // Las posiciones del dibujo indexado tienen que leerse bien del
        // arreglo big-endian. Cada vértice grabado: x, y, z, color.
        bool ok = frame->verts.size() >= 24;
        for (int v = 0; ok && v < 3; v++) {
            for (int k = 0; k < 3; k++) {
                uint32_t got = frame->verts[12 + v * 4 + k];
                if (got != bits(tri[v * 3 + k])) {
                    ok = false;
                    fprintf(stderr, "vértice %d comp %d: %08x (se esperaba %08x)\n", v, k, got, bits(tri[v * 3 + k]));
                }
            }
        }
        CHECK(ok, "las posiciones indexadas no salen del arreglo big-endian");
    }
    CHECK(sIrqs[TUNA_GX_IRQ_PE_FINISH] == 1, "draw done llegó %d veces", sIrqs[TUNA_GX_IRQ_PE_FINISH]);

    // Tuna Kart: un cuadro con una copia de EFB a textura que los siguientes
    // no repiten (los iconos de los vehículos) no se puede saltar.
    auto xfbCopy = [] {
        bp(0x49, 0);
        bp(0x4A, (639u) | (455u << 10));
        bp(0x4B, 0x00200000u >> 5);
        bp(0x4D, 640 * 2 / 32);
        bp(0x52, 1u << 14);
        tuna_gx_end_frame();
    };
    bp(0x49, 0);
    bp(0x4A, (63u) | (63u << 10));
    bp(0x4B, 0x00300000u >> 5);
    bp(0x4D, 64 * 4 / 32);
    bp(0x52, 6u << 4);  // RGBA8 a textura
    xfbCopy();
    const uint64_t withCopy = gpu::frameQueue().latestNumber();
    xfbCopy();
    xfbCopy();
    const uint64_t newest = gpu::frameQueue().latestNumber();
    {
        auto f = gpu::frameQueue().latest();
        CHECK(f && f->copyAddrs.empty(), "el último cuadro no debería tener copias a textura");
    }
    bool must = false;
    auto first = gpu::frameQueue().next(withCopy - 1, &must);
    CHECK(first && first->number == withCopy && must, "el cuadro con la copia a textura se perdió (llegó %llu, obligatorio %d)",
          first ? (unsigned long long)first->number : 0ull, (int)must);
    if (first) {
        CHECK(first->copyAddrs.size() == 1 && first->copyAddrs[0] == 0x00300000u, "destino de la copia mal grabado");
        CHECK(first->freshCopies, "la primera copia a un destino tenía que marcarse como nueva");
        auto second = gpu::frameQueue().next(first->number, &must);
        CHECK(second && second->number == newest && !must, "después del obligatorio tenía que seguir el más nuevo");
    }
    printf(sFails ? "tuna_gx_selftest: %d fallas\n" : "tuna_gx_selftest: todo bien\n", sFails);
    return sFails ? 1 : 0;
}
