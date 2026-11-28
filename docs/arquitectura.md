# Tuna Kart: Mario Kart Wii en la RG35XX H sin Aurora

## De dónde sale

- **WiiCompiled** (fork VR de iChris4, GPLv3): recompilación estática de Mario
  Kart Wii. Un traductor en C# (.NET 8) convierte el `main.dol` de tu disco a
  C++ en la PC; un runtime en C++ hace de Wii (memoria, hilos de OS, DVD,
  NAND, audio, mandos). Ya compila para Linux aarch64 y Android arm64.
- **Aurora + Dawn**: su capa gráfica. Aurora es una API GX "a nivel de código
  fuente" sobre WebGPU; en Linux Dawn solo trae Vulkan. La RG35XX H con KNULLI
  no tiene Vulkan: Aurora no sirve ahí.
- **Tuna**: la GPU de Tuna Galaxy (de GalaxyQuest, dominio público, más los
  arreglos para la Mali-G31). Interpreta el flujo de comandos GX como la GPU
  real, graba cuadros y los dibuja con GLES 3.2.

## La idea

Aurora necesita que cada función GX del SDK se reescriba a mano (WiiCompiled
sobrescribe 132 funciones GX y deja 206 como "fatal stubs" que paran el
juego). Tuna no: entiende los registros de la GPU. Así que el SDK GX original
del juego (recompilado como el resto) vuelve a hacer su trabajo y escribe el
write-gather pipe (0xCC008000); el runtime ya enruta esas escrituras
(`GX_HLE_FIFO_Write*` en `memory.cpp`) y ahora van a `tuna_gx_pipe_*`.

| Pieza | Con Aurora | Con Tuna |
|---|---|---|
| Comandos GX | 132 funciones sobrescritas → API de Aurora; el resto del pipe se re-interpreta en `gx_fifo.cpp`/`gx_dl.cpp` | El SDK del juego escribe el pipe; `tuna_gx` lo interpreta (BP/CP/XF, listas, copias del EFB) |
| Funciones GX sin implementar | 206 paradas fatales | Ninguna: corre el código original |
| Inicio y FIFO del SDK | `gx_init.cpp` | Se mantienen como HLE mínimo (GXInit, Set/Get CPU/GP FIFO) |
| Draw done / tokens | Hilo GX de WiiCompiled | Interrupciones PE de `tuna_gx` → OS HLE del runtime |
| Render | Dawn (Vulkan) | Renderer GLES de Tuna (texturas de datos, máscaras de la Mali, caché de shaders, subida en otro hilo) |
| Ventana, cuadro, imgui | `aurora_*` (101 funciones) | Frontend SDL2/GLES de Tuna; VR, Metal, D3D12, imgui fuera |
| Mandos y audio | SDL3 | SDL2 de KNULLI (con el gptk de PortMaster) |

## Diferencias que `tuna_gx` ya resuelve

- **Memoria**: GalaxyQuest tenía la memoria de la Wii en 0x80000000 del host.
  WiiCompiled la mapea en otra base; `tuna_gx_set_memory` y
  `port_phys_to_host` traducen las direcciones físicas.
- **Byte order**: en GalaxyQuest los arreglos de vértices y las matrices
  estaban en el orden del host (datos cocinados, CPU nativo). En WiiCompiled
  toda la memoria del invitado es big-endian: `gArraysBigEndian`.

`tuna_gx_selftest` lo comprueba: un flujo GX escrito como lo haría el SDK
(estado, un dibujo directo, uno indexado desde un arreglo big-endian, draw
done y copia al XFB) sale como un cuadro con 2 draws y las posiciones
correctas.

## Fases

1. **Tuna GX como biblioteca** (hecha): `tuna_gx_core` (intérprete +
   grabador + pipe) y `tuna_gx_gl` (renderer), con prueba en la PC.
2. **Runtime sin Aurora**: opción de CMake que no compila Aurora/Dawn; el
   pipe a `tuna_gx`; quitar las sobrescrituras GX salvo inicio/FIFO; draw done
   y tokens por interrupciones del PE.
3. **Frontend de Tuna**: ventana SDL2 + GLES, el VI del runtime cierra el
   cuadro (`tuna_gx_end_frame`), el renderer en el hilo principal.
4. **SDL3 → SDL2**: mandos (GameCube/Wii Remote como gamepad), audio.
5. **Consola**: compilar el runtime y el juego traducido para aarch64,
   paquete PortMaster, rendimiento.

## Cosas a decidir más adelante

- **Compilación**: el juego traducido son decenas de miles de funciones en
  C++. En Docker con emulación ARM64 puede tardar horas.
- **Región**: WiiCompiled acepta RMCP01, RMCE01 y RMCJ01 limpios.
- **Licencia**: el binario combinado es GPLv3 (por WiiCompiled): si lo
  repartes, también el código.
