# Fase 2: el runtime de WiiCompiled sin Aurora

## Qué ya está (0.2.0)

`wiicompiled_overlay/runtime/src/hle/gx_tuna/gx_tuna.cpp` reemplaza toda la
carpeta `runtime/src/hle/gx` de WiiCompiled (338 sobrescrituras de funciones
GX, 206 de ellas paradas fatales) por 16:

| Sobrescritura | Por qué se queda |
|---|---|
| `GXInit`, `__GXFifoInit`, `__GXPEInit` | El original escribe registros de PI/CP/PE que el runtime no emula. Se deja el estado del SDK en memoria igual que lo dejaba WiiCompiled |
| `GXInitFifoBase`, `GXSetCPUFifo`, `GXSetGPFifo`, `__GXSaveFifo`, `GXGetCPUFifo` | Registros de la FIFO: aquí el write-gather pipe siempre va a Tuna |
| `GXBeginDisplayList`, `GXEndDisplayList` | Mientras se graba una lista, los bytes van a memoria del invitado |
| `GXFlush`, `GXDrawDone`, `__GXFinishInterruptHandler` | Tuna procesa la FIFO al vaciarla: al volver, ya "terminó de dibujar" |
| `GXSetDrawSync` | Tokens sin interrupción, como en WiiCompiled |
| `__GXInitRevisionBits`, `GXResetWriteGatherPipe` | Registros de la CPU (WPAR) |

Todo lo demás (TEV, texturas, matrices, luces, copias del EFB, `GXBegin`…)
lo hace el SDK original del juego, traducido como el resto, escribiendo el
write-gather pipe. `GX_HLE_FIFO_Write*` (que `memory.cpp` ya llama con cada
escritura a 0xCC008000) va a `tuna_gx_pipe_*`.

`gx_tuna.cpp` compila contra los encabezados de WiiCompiled.

## Preparar tu disco (NTSC-U, RMCE01)

WiiCompiled solo acepta discos limpios: el `main.dol` y el `StaticR.rel`
tienen su SHA-256 fijado en `projects/mkwii-ntsc-u/recomp.yml`.

En Dolphin: clic derecho en Mario Kart Wii → **Propiedades** → **Sistema de
archivos**:

1. Clic derecho en la partición de datos → **Extraer datos del sistema** a
   una carpeta; de ahí sale `sys/main.dol`.
2. Abre la partición → carpeta `rel` → clic derecho en `StaticR.rel` →
   **Extraer archivo**.

Copia los dos a `C:\tuna-kart\third_party\wiicompiled-tuna\Assets\`.

## Traducir

`scripts/translate.sh` corre el traductor (.NET 8) sobre la copia con la
capa de Tuna. Como ya no hay sobrescrituras para casi todo GX, el traductor
convierte también esas funciones del SDK. El resultado (`generated/`) es
código derivado de tu disco: se queda en tu PC, nunca en GitHub.

## Lo que sigue

Estos archivos de WiiCompiled usaban la capa GX vieja o Aurora y hay que
adaptarlos para que el runtime compile sin Aurora:

- `runtime/src/hle/vi.cpp`: presenta el XFB con Aurora → `tuna_gx_end_frame`
  y el renderer de Tuna.
- `runtime/src/main.cpp`: ventana, bucle y eventos de Aurora → frontend SDL2
  + GLES de Tuna.
- `runtime/src/hle/os/os_cache.cpp`, `os_reset.cpp`: avisos a la capa GX
  vieja (invalidar texturas, reinicio).
- `runtime/src/dynamic_aspect.cpp`: relación de aspecto vía Aurora.
- `runtime/src/hle/input/pad.cpp`, `wpad.cpp`, `wii_remote_input.cpp`:
  `aurora_pad` y SDL3 → SDL2.
- Fuera: `settings_overlay.cpp` (imgui), `src/vr/`, `steam_input_layout.cpp`,
  `physical_wheel.cpp`, `voice_chat`, `discord_presence.cpp`.
- `runtime/CMakeLists.txt`: opción sin Aurora/Dawn que agrega `tuna_gx`.

El plan es compilar primero para x86 en WSL (con Mesa) para iterar rápido, y
después para la consola.
