# Tuna en Tuna Kart: lo mismo que en Tuna Galaxy

Comparado con `leonelavelarv-debug/tuna` 0.2.27 (`port/galaxy`).

## GPU (tuna_gx)

`tuna_gx/src` es la GPU de Tuna 0.2.27 (GalaxyQuest 127778cc + parche
`0001-vs-texturas-de-datos-mali.patch`): `gl_renderer`, `gl_shadergen`,
`gx_recorder`, `tex_decode` y sus encabezados son **idénticos línea por
línea**. Solo `gpu.h`, `gpu_cp.cpp` y `gx_recorder.cpp` cambian, para leer
la memoria big-endian de WiiCompiled (`gArraysBigEndian`). Ya trae:

| Función | Variable |
|---|---|
| Vertex shader con texturas de datos (Mali sin SSBO en el VS) | `TUNA_VS_TEX` |
| Arreglo de luces sin NaN | `TUNA_NANFIX` |
| Máscara por componente (bug `ivec4 & 255` del Mali r20p0) | siempre |
| Caché de display lists con hash por época de sincronización | `TUNA_DL_HASH` |
| Corte de cada cuadro en su copia a XFB | `TUNA_CUT_AT_COPY` |
| Corte de cuadros sin copia (16 MB de comandos / 32 MB de vértices) | siempre |
| EFB conservado entre cuadros (sin destellos azules) | `TUNA_KEEP_EFB` |
| Subida de cada cuadro en el hilo de preparación (EGL compartido) | `TUNA_UPLOAD_WORKER` |
| Compilación de shaders en otro hilo + caché binaria | siempre |
| Vistas de depuración en vivo y captura de 6 cuadros | `TUNA_DEBUG`, `PETARI_GLVIS` |
| Atraso del renderer para el freno | `TUNA_SYNC` |

## Frontend (tuna_host, como knulli_main.cpp)

| Tuna Galaxy | Tuna Kart |
|---|---|
| Render en el hilo principal, juego en sus hilos | igual: `tuna_host_run` en el principal, el runtime y sus fibras en el hilo "juego" (64 MB de pila) |
| SDL2 + GLES 3.2, pantalla completa al tamaño de la pantalla | igual (`TUNA_FULLSCREEN` en la PC) |
| `TUNA_VS_TEX=auto` según `GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS` | igual |
| Caché `shaders.bin` / `shaders-vstex.bin`; la de depuración en /tmp | igual (`TUNA_CACHE`) |
| Presentación con shader: XFB a 4:3, `TUNA_FLIP` | igual, más `TUNA_STRETCH` |
| `TUNA_SCALE` | igual (gana a `resolution_multiplier`) |
| Pantalla de color si el driver o el renderer fallan | igual |
| Retrace fijo de 59.94 Hz (`TUNA_VI=fijo`) | el VI de WiiCompiled ya es un reloj fijo |
| Freno: `TUNA_SYNC_LAG` cuadros de atraso → hasta 3 retraces | igual, en `VIWaitForRetrace` |
| Log cada 10 s: fps, renderizados, esperas; update/render/presentar/swap | igual, más GX por cuadro y preparación |
| Perfilador por muestreo `TUNA_PROFILE` (SIGPROF, símbolos, dladdr) | igual (`tuna_gx/src/tuna_stats.cpp`), hilos principal, juego y preparación |
| L3 / R3 de depuración | igual (puerto 1); en la PC también F11 / F12, y F12 guarda una captura PNG |
| Salir con SIGTERM de PortMaster | igual |
| Lanzador PortMaster con `env.txt`, gobernador performance, gptk | igual (`packaging/portmaster`) |
| `deploy_knulli.ps1`, build Docker ARM64 | igual (`scripts/`) |

## Lo que no aplica a Mario Kart Wii

| Tuna Galaxy | Por qué no |
|---|---|
| Paso de lógica extra (`TUNA_FRAMESKIP`), `TUNA_SKIP_VIEW` | son parches al código fuente de Galaxy (`GameSystem::frameLoop`); aquí el juego es recompilado, sin fuente |
| Arreglo de `ScenarioSelectScene` | escena de Galaxy |
| Wiimote + Nunchuk, puntero, inclinación, saltar escenas (`TUNA_SKIP_HOLD`) | Mario Kart Wii se juega con el mando de GameCube |
| Ventana de 32 bits / ejecutable en 0x98000000 | WiiCompiled tiene su propia memoria del invitado |
| Informe de cierre propio (`crash.log`) | WiiCompiled ya escribe el suyo (`UserData/Logs`) y atiende las faltas de memoria del juego: un segundo manejador lo rompería |
| `.pak` de la fase 1, cocinador, `tuna_selftest`, `tevcheck` | Tuna Galaxy tampoco usa el `.pak` en su port; `tevcheck` queda para cuando haya un fallo de shader en la Mali |

## Sin Aurora

La copia para Tuna no trae `aurora-main` (ni Dawn, ni SDL3, ni imgui). Lo que
el runtime tomaba de ahí:

| De Aurora | Ahora |
|---|---|
| Capa GX (`hle/gx`, 338 sobrescrituras) | `hle/gx_tuna` (16) + el SDK GX del juego + Tuna GX |
| Ventana, cuadro, eventos (`aurora_*`, `aurora_events.h`) | `tuna_host` + `tuna_events.h` |
| `aurora::gx/pad/si/vi/mtx` en CMake | `mkw::tuna_gfx` |
| PAD (`aurora_pad`, SDL3) | `hle/input/pad.cpp` con SDL2 |
| VI (`VIConfigure`, escala, aspecto) | el host de Tuna |
| Encabezados `dolphin/*.h` | `runtime/include/dolphin/{types,pad,vi}.h` propios |
| Caché de pipelines de Dawn | caché de programas GLES de Tuna |
| Audio SDL3 | SDL2 |
