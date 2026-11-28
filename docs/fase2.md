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

## 0.3.0: el runtime sin Aurora

El runtime de WiiCompiled compila con `MKW_TUNA_GX=ON` (por defecto en la
copia para Tuna) sin Aurora ni Dawn. Comprobado en x86: el runtime entero
compila (`mkw_tuna_runtime_audit`) y, con `nm`, lo único sin definir es lo
que pone el juego traducido (funciones `*_8xxxxxxx`, registro de funciones,
`abi_bridge.cpp`, `os_alarm.cpp`, `runtime/game/`).

### CMake

`runtime/cmake/TunaGx.cmake` (overlay) agrega `tuna_gx` y hace que
`aurora::gx/pad/si/vi/mtx` sean alias de `mkw_tuna_gfx` (Tuna GX + GLES +
SDL2). `RuntimeLibrary.cmake` y `PublicProducts.cmake` no cambian. De
`aurora-main` solo quedan los encabezados del SDK (`dolphin/*.h`).

### Qué se borra (`tools/tuna_drop.txt`)

| Fuera | Por qué |
|---|---|
| `hle/gx` | la capa GX de Aurora (ya en 0.2.0) |
| `settings_overlay`, `friend_code_keyboard`, `controller_mapping_wizard` | imgui de Aurora |
| `dynamic_aspect` | relación de aspecto dinámica vía Aurora; la consola es 4:3 |
| `src/vr/*` (menos `mkw_vr_culling.cpp`) | OpenXR |
| `steam_input_layout`, `discord_presence`, `voice_chat`, `external_audio_macos` | servicios de escritorio |
| `wii_remote_input`, `wiimote/`, `input_bindings`, `input_expr`, `motion_trick*`, `physical_wheel` | mandos con SDL3 (Wii Remote real, mapeos de Dolphin, volante USB) |

Se borran de la copia, no solo de CMake: el traductor indexa las
sobrescrituras de todo `runtime/src`. Por eso **hay que traducir de nuevo
después de `fetch_sources.sh` 0.3.0**.

### Qué se sustituye (overlay)

- `include/aurora_events.h`: mismas funciones (`UpdateAuroraAndProcessEvents`,
  `ExitForAuroraWindowClose`...) sobre `tuna_host`.
- Encabezados sin implementación: `settings_overlay.h`, `steam_input_layout.h`,
  `friend_code_keyboard.h`, `voice_chat.h`, `vr/openxr_integration.h`.
- `src/tuna/tuna_runtime_stubs.cpp`: lo que los archivos borrados definían
  (hilo GX → no hay; Wii Remote → ninguno; Discord, volante, agitar → no-op;
  `VIConfigure`/`VISetFrameBufferScale` del VI de Aurora).
- `include/tuna_gx_runtime.h`: `GxNotifyGuestRamDmaWrite` (os_cache) y
  `g_gxFrameCount`.
- `src/hle/input/pad.cpp`: PAD con SDL2 GameController (ver abajo).
- `src/audio_backend.cpp` + `.h`: SDL2 con `SDL_QueueAudio` (120 ms de cola
  como antes; la ganancia se aplica en software).

### Qué se parchea (`patches/wiicompiled-runtime.patch`)

- `main.cpp`: sin `aurora_initialize`; abre la ventana con `tuna_host_init`
  (pantalla completa en aarch64, ventana de 640x480 en la PC;
  `TUNA_FULLSCREEN=0/1` lo cambia) y cierra con `tuna_host_shutdown`.
- `hle/vi.cpp`: en cada retrace vacía la FIFO a Tuna y, si Tuna publicó un
  cuadro nuevo (termina en la copia EFB→XFB), lo presenta. Sin VR, imgui ni
  hilo GX.
- `hle/os/os_cache.cpp`: `tuna_gx_runtime.h` en lugar de `gx_internal.h`.
- `hle/sc.cpp`: `SCGetAspectRatio` = 4:3 salvo que `Config.toml` pida
  `widescreen = true`.
- `CMakeLists.txt`: opción `MKW_TUNA_GX`, objetivo `mkw_tuna_runtime_audit`,
  pruebas del host apagadas.

### Frontend de Tuna (`tuna_gx/src/host.cpp`, `tuna_host.h`)

SDL2 + GLES 3.2 sobre EGL (`SDL_HINT_VIDEO_X11_FORCE_EGL`: el renderer de
Tuna crea un contexto compartido con EGL para su hilo de preparación). EFB de
640x456 (× `resolution_multiplier`), copia al XFB a pantalla con barras en
4:3 (`TUNA_STRETCH=1` llena la pantalla). Solo dibuja cuando hay un cuadro
nuevo. Todo en el hilo principal (donde corren las fibras del juego).

### Mandos

El mando de la consola es el mando de GameCube del puerto 1 (otros gamepads,
puertos 2-4). Posiciones de SDL: A abajo → A, B derecha → B, X izquierda → X,
Y arriba → Y, L1 → L, R1/R2 → R, L2 y Select → Z, Start, cruceta, stick →
stick, stick derecho → C-stick. `TUNA_PAD_SWAP_AB=1` cambia A/B y X/Y.
Vibración con `SDL_GameControllerRumble`. Sin Wii Remote: WPAD/KPAD ven los
canales vacíos (Mario Kart Wii acepta el mando de GameCube en todo).

## Probar en la PC (WSL)

```
bash scripts/setup_wsl.sh                      # ahora también libsdl2-dev
bash scripts/fetch_sources.sh
TUNA_AUDIT=1 bash scripts/build_runtime.sh     # el runtime sin juego
bash scripts/translate.sh                      # de nuevo, con la copia 0.3.0
bash scripts/build_runtime.sh                  # sale build-runtime-x86_64/WiiCompiled
```

## 0.4.0: Tuna como en Tuna Galaxy, sin nada de Aurora

- `aurora-main` se borra de la copia; los tipos del SDK que usa el runtime
  están en `runtime/include/dolphin/` (propios), `aurora_events.h` pasa a
  `tuna_events.h` y CMake enlaza `mkw::tuna_gfx`. Fuera también las ramas
  de Aurora/Dawn de `CMakeLists.txt` y la caché de pipelines de Dawn.
- Hilos como Tuna Galaxy: `main.cpp` corre el juego en su propio hilo y el
  hilo principal queda en `tuna_host_run` (eventos, mandos, update/render,
  presentación con vsync, log de 10 s, perfil). `vi.cpp` ya no dibuja:
  vacía la FIFO a Tuna en cada retrace y marca el negro.
- Mandos: el hilo principal los lee y deja una instantánea; `PADRead` la copia.
- Freno `TUNA_SYNC_LAG` en `VIWaitForRetrace`; perfilador `TUNA_PROFILE`;
  L3/R3 con `TUNA_DEBUG`; `TUNA_VS_TEX`, `TUNA_FLIP`, `TUNA_SCALE`,
  `TUNA_STRETCH`, `TUNA_CACHE`.
- `-mcpu=cortex-a53` para la consola (`MKW_AARCH64_CPU`), no `native`.
- Paquete `packaging/portmaster` (modo portátil de WiiCompiled: el lanzador
  crea `portable.txt` y `UserData/Config.toml` con `dvd_root`),
  `scripts/build_aarch64.sh` y `scripts/deploy_knulli.ps1`.

Tabla completa en [tuna.md](tuna.md).

## 0.4.1: primer arranque en la PC

La 0.4.0 enlazó con el juego y arrancó hasta la pantalla de advertencia
(`StrapScene::draw`), donde `GXLoadTexObj` llamó a la dirección 0: el
`GXInit` propio de `hle/gx_tuna` dejaba en cero las regiones de TMEM y el
callback de región de textura (`__GXDefaultTexRegionCallback`).

- Ya no se sobrescribe `GXInit`: corre el del juego, que deja el estado del
  SDK completo y manda el estado inicial de la GPU por la FIFO (`__GXInitGX`).
- Los registros de la GPU (CP 0xCC000000, PE 0xCC001000, PI 0xCC003000, MEM
  0xCC004000) tienen una copia en memoria (`TunaGx_MmioRead/Write` en
  `gx_tuna.cpp`; `memory.cpp` los consulta antes de bloquear un acceso a
  MMIO): lo escrito se lee igual; el estado del CP dice "en reposo" y el
  token del PE sale de Tuna.
- `setup_wsl.sh`: si `apt` no tiene `dotnet-sdk-8.0` (Ubuntu 26.04), lo
  instala con el script oficial de Microsoft.

Hay que volver a traducir: cambió una sobrescritura.

## 0.4.2: registros de la GPU en la memoria plana

Con la 0.4.1 se abrió la ventana (negra) y el juego paró en `__GXInitGX`
leyendo el PE (`0xCC001002`): en la memoria plana de WiiCompiled el código
traducido lee directo y la ventana de MMIO es `PROT_NONE`, así que la lectura
caía en el manejador de faltas, no en `memory.cpp`. Ahora
`guest_flat_memory.cpp` abre de lectura y escritura las páginas
`0xCC000000`-`0xCC004FFF` y `gx_tuna.cpp` guarda ahí (en big-endian) los
registros CP/PE/PI/MEM, con el CP siempre en reposo y el token del PE de Tuna
actualizado tras cada vaciado. Las escrituras siguen por `memory.cpp`.

## 0.4.3: el juego vuelve a copiar a pantalla

La 0.4.2 arrancó (ventana, audio) pero la pantalla quedaba negra: el log decía
`gx: cuadro N cortado sin copia a XFB: 4194304 palabras, 53000 draws`. El
juego copió a pantalla una sola vez: WiiCompiled sobrescribía `GXCopyDisp`
para avisar al VI qué XFB quedó listo (`VI_HLE_SetXfbReady`), cerrar el
cuadro y esperar al retrace; sin el aviso, el administrador de XFB de EGG
nunca ve mostrado el búfer copiado y se queda sin XFB libre.

Ahora `gx_tuna.cpp` registra un envoltorio (`REGISTER_NATIVE_WRAPPER_AS`)
que corre el `GXCopyDisp` del juego (la copia llega a Tuna, que corta ahí el
cuadro) y después avisa al VI y cierra el cuadro como WiiCompiled. Hay que
volver a traducir.

En WSL sin aceleración (`DRI3 error` → llvmpipe) el render va por software:
sirve para ver la imagen, no para medir.

## 0.4.4: el callback de draw done

Con la 0.4.3 el juego seguía sin copiar más de una vez. La pantalla asíncrona
de EGG copia solo si el administrador de XFB está listo; después registra un
callback con `GXSetDrawDoneCallback` que, cuando la GPU termina, pasa el XFB
copiado al VI (`VISetNextFrameBuffer`). En la consola lo llama la
interrupción "finish" del PE (`__GXFinishInterruptHandler`); el reemplazo de
ese manejador en `gx_tuna.cpp` solo levantaba banderas.

- `GXSetDrawDoneCallback` queda en `gx_tuna.cpp` y el manejador lo llama en
  contexto de interrupción (`GuestInterruptCallbackContext`), en `GXDrawDone`
  y cuando Tuna procesa un draw done no bloqueante (BP 0x45) al vaciar la FIFO.
- Diagnóstico en el log (las primeras 6 veces): `GXCopyDisp -> XFB`,
  `GXSetDrawDoneCallback(...)`, `callback de draw done ...`.

Hay que volver a traducir (sobrescritura nueva).

## 0.4.5: teclado en la PC

Con la 0.4.4 el juego llega a la pantalla de título ("Press the A Button") a
unos 59 fps en WSLg con llvmpipe. Para pasar de ahí sin mando, el teclado se
suma al puerto 1 (el puerto 1 cuenta como conectado aunque no haya mando):

| Tecla | Mando de GameCube |
|---|---|
| Flechas | stick |
| X | A (acelerar, aceptar) |
| Z | B (frenar, regresar) |
| C | X |
| S | Y |
| A | L (objeto) |
| D o Shift | R (derrapar, saltar) |
| Q | Z |
| Enter | Start |
| I J K L | cruceta |
| Teclado numérico 8 4 2 6 | C-stick |

`TUNA_KEYBOARD=0` lo apaga. Un mando conectado sigue funcionando a la vez.
No hace falta volver a traducir (las sobrescrituras no cambian).

## 0.4.6: copias de EFB a textura que duran

Con el teclado se llegó a una carrera (Mario Circuit) y aparecieron defectos:
los botones de vehículos vacíos y sin el modelo en la selección, ruido en el
piso durante la carrera y los personajes con un solo ojo.

Mario Kart Wii dibuja algunas texturas en el EFB y las copia a la memoria
(`GXCopyTex`) una sola vez, al cargar una pantalla, y las usa mientras dura.
Tuna no escribe esas copias en la memoria del juego (quedan en la GPU), y
tenía dos supuestos de Super Mario Galaxy, que repite sus copias cada cuadro:

- **El grabador olvidaba una copia a los 8 cuadros** y desde ahí decodificaba
  la memoria del juego, que nunca recibió la copia: textura vacía o basura.
  Ahora dura mientras se siga usando (y la memoria de su destino no cambie);
  se olvida a los 10 s sin uso. La comparación de la memoria toma tres
  muestras (principio, mitad, final), no solo el primer bloque.
- **El renderer salta cuadros** cuando va atrasado (en la PC con llvmpipe
  dibuja ~30 de 60). Si el cuadro saltado era el que hacía la copia, esa
  textura no existía nunca. Ahora un cuadro con copias a textura que el
  siguiente no repite no se salta (`FrameQueue::next`, `losesCopies`): la
  cola los guarda (hasta 4), la preparación no los reemplaza y el hilo de
  preparación espera (hasta 250 ms) a que el principal lo tome. El log lo
  dice: `cuadro N dibujado aunque llegó tarde`.
- Las texturas de copia en la GPU se borraban a los 120 cuadros sin
  **escribirse**; ahora a los 120 sin escribirse **ni usarse**.

Las copias que se repiten cada cuadro (efectos de pantalla) no cambian: se
pueden seguir saltando cuadros.

**F12 (captura).** Guarda la pantalla en `Capturas/` (junto a `Cache`) y
escribe en el log lo que dibujan los 2 cuadros siguientes. Con
`TUNA_DEBUG=1`, F11 cambia la vista de depuración (como L3 en el mando).

No hace falta volver a traducir.

## 0.4.7: copias hechas con la pantalla en negro

Con la 0.4.6 los botones de vehículos pasaron de vacíos a **negros**: el
grabador ya los resolvía como copias, pero la GPU nunca hizo esas copias.

- Mario Kart Wii dibuja los iconos mientras la pantalla está en negro (VI
  en negro mientras carga la página). El host no dibujaba nada con la
  pantalla en negro. Ahora los cuadros que hacen copias a textura se dibujan
  igual, sin mostrarse (`Renderer::frameMakesTexCopies`).
- Un cuadro con copias a un destino nuevo (`Frame::freshCopies`: el cuadro
  anterior no copiaba ahí) compila sus shaders en el momento, sin pasarlos a
  segundo plano: si no, la copia saldría sin los modelos cuyo shader aún se
  compilaba. Las copias de cada cuadro (efectos) no esperan.
- F12 anota en el log, para cada lote, los generadores de coordenadas, la
  configuración del TEV y las texturas (para el ojo que falta).

En las capturas de la 0.4.6 con `TUNA_DEBUG=1`, la vista "textura 0" ya
muestra la cara con un solo ojo: el problema está en las coordenadas o la
textura del ojo, no en la iluminación ni en el TEV.

No hace falta volver a traducir.

## 0.4.8: el EFB completo (640x528)

Con la 0.4.7 los iconos de los vehículos ya salen. El log de F12 explicó el
ojo y el fantasma de la carrera: Mario Kart Wii usa la parte del EFB que no
se ve como zona de trabajo.

- Su imagen visible es de 608x456, pero el EFB de la GPU de la Wii mide hasta
  640x528. En la selección de personaje el juego dibuja **cada ojo** en un
  cuadro de 32x32 en la fila 456 (`COPY src 0,456 32x32` y `32,456`) y lo
  copia como la textura del ojo de la cara.
- En la carrera, los pasos del brillo (copias `src 488,414 152x114`, `76x57`
  y otras) se dibujan en la esquina 488..640 x 414..528.
- Tuna medía su EFB por la copia al XFB (608x456) y lo estiraba a 640x456:
  lo de abajo de la fila 456 quedaba fuera y la esquina caía dentro de la
  imagen. De ahí el ojo que faltaba, el rectángulo oscuro y la imagen vieja de
  la pista sobre el piso.

Ahora el destino de render cubre el EFB entero, `kEfbW` x `kEfbH` = 640x528
(por la escala), y los viewports, recortes y copias se escalan contra ese
tamaño. La copia al XFB toma solo la parte visible (608x456), que el host
estira a la pantalla 4:3 como antes.

No hace falta volver a traducir.

## 0.4.9: F12 guarda las copias de EFB

Con la 0.4.8 la imagen vieja de la pista desapareció de la carrera y el
modelo grande del vehículo apareció en su selección. Quedan:

- **El ojo derecho de los personajes.** El log muestra el mecanismo: el
  juego dibuja los ojos en la franja oculta (viewport `0,456 608x72`, quads
  con textura indirecta: la dirección de la mirada) y los copia
  (`COPY src 0,456 32x32` ojo izquierdo, `src 32,456` ojo derecho). La cara
  los usa en los mapas 1 y 2 (generadores 1 y 2 desde la normal, `05086`).
  El izquierdo sale; el derecho no.
- **Un rectángulo más claro abajo a la derecha en la carrera** (desde
  ~369,197 nativo). El brillo hace: copia de la escena entera, copia del
  rincón visible 488,414 120x42 (para restaurarlo al final), reducción a la
  esquina 488,414 152x114, umbral (copia I8), desenfoque de 8 muestras, y
  suma a pantalla completa (`blend 307,1`).

Para verlos, F12 ahora guarda también, en `Capturas/copias_HHMMSS/`, cada
copia de EFB del siguiente cuadro dibujado (`copia_NN_destino_fmt_src_WxH`,
en orden, con su alfa aparte) y el EFB completo de 640x528 al copiarlo al
XFB (`efb_completo_al_copiar_al_xfb`).

No hace falta volver a traducir.

## 0.4.10: texturas indirectas completas

Las copias de F12 (0.4.9) mostraron que las texturas de los ojos (`COPY src
0,456 32x32` y `32,456`) no tienen un ojo: solo el borde de un círculo,
como si el iris estuviera corrido fuera de su cuadro. El iris se dibuja con
una textura indirecta (con ella se mueve la mirada).

El generador de shaders de Tuna solo sumaba la matriz estática a la
coordenada normal. Ahora sigue a la GPU de la Wii (como Dolphin), en texeles
de la textura de cada etapa:

- formato de las coordenadas indirectas (8, 5, 4 o 3 bits) y su sesgo
  (-128 con 8 bits, +1 con los demás);
- matriz estática, o dinámica S/T (coordenada normal por S o T, con la escala
  de la matriz, guardada en `indMtx[...].w`);
- recorte de la coordenada normal ("wrap" 256/128/64/32/16, o **cero**: la
  coordenada sale solo de la textura indirecta);
- suma a la coordenada de la etapa anterior (`tevcoord`, "add prev").

Las etapas sin indirecta usan la coordenada de siempre.

El rectángulo claro de la carrera no viene del brillo (sus copias están
bien). Antes del brillo el juego dibuja las sombras en el alfa del EFB (lotes
`cmask 8`, suma y resta) y oscurece con un cuadro que mezcla con ese alfa
(`blend 304,305`). Para verlo, F12 guarda además el EFB antes de esos lotes
(`efb_antes_del_lote_NN_solo_alfa` / `_mezcla_con_alfa_del_efb`).

Los shaders cambian: la caché se rehace sola la primera vez. No hace falta
volver a traducir.

## 0.4.11: shaders de las copias parciales en el momento

Con la 0.4.10 el rectángulo claro de la carrera desapareció: era el
minimapa, que ahora sí dibuja la pista (usa texturas indirectas). Las copias
de los ojos cambiaron (ya no sale el borde de un círculo, sino el brillo del
ojo), pero a Mario le sigue faltando un ojo, también en la vista "textura 0":
la textura de la cara se lee con una coordenada equivocada de ese lado.

Con la caché de shaders rehecha, dos iconos de vehículos salieron negros otra
vez: se copiaron antes de que sus shaders terminaran de compilar. Ahora los
draws que terminan en una copia de una parte de la pantalla (iconos, ojos,
pasos del brillo) compilan su shader en el momento. Los de una copia de la
pantalla entera (la escena antes de un efecto) siguen en segundo plano: esa
copia se repite cada cuadro y se corrige sola.

Vistas de depuración nuevas (`TUNA_DEBUG=1`; `TUNA_VIEW=n` arranca en la
vista n, F11 pasa a la siguiente):

- 14: coordenada de textura 0 (su fracción en rojo y verde);
- 15: coordenada de textura 0 en bruto (0..1 queda en el centro del rango);
- 16: índice de la matriz con que se generó la coordenada 0 (por vértice o
  el de los registros).

No hace falta volver a traducir.

## 0.4.12: el juego espera al renderer en vez de tirar cuadros con copias

Con la 0.4.11 el tercer icono de vehículo salió negro. La página dibuja los
iconos de todos los vehículos al cargar, uno por cuadro; el renderer en la PC
(llvmpipe) dibuja ~20 cuadros por segundo, y la cola de cuadros obligatorios
(los que tienen copias que no se repiten) tenía 4 lugares y tiraba el más
viejo al llenarse. Ahora tiene 6 y, llena, `FrameQueue::publish` hace esperar
al juego (hasta 2 s) a que el renderer tome uno, como si la GPU estuviera
ocupada.

Las vistas 14 a 16 de la 0.4.11 quedaron tapadas por el fondo del menú, que
se dibuja después a pantalla completa. Ahora solo se aplican a los modelos con
matrices por vértice (personajes, karts); lo demás se dibuja normal. Vista 17:
la textura 0, también solo en esos modelos.

No hace falta volver a traducir.

## 0.4.13: más diagnóstico del ojo

Con la 0.4.12 los iconos de todos los vehículos salen. Las vistas mostraron
que la zona de los ojos es otro dibujo: lote de 7 draws sin matrices por
vértice (`flags 0002a`), textura 6 en **espejo** en S y T (`mode0 19a`), con
las dos copias del brillo de los ojos. Un ojo se dibuja y el otro debería
salir de la misma imagen reflejada; de ese lado la textura sale transparente
y la prueba de alfa lo descarta (se ve la piel de la cabeza).

- Las vistas 14 a 17 ahora se aplican a los modelos iluminados (canal 0 con
  luz), no solo a los de matrices por vértice: incluyen la zona de los ojos.
- F12 guarda también las texturas normales de los modelos iluminados del
  cuadro (`textura_NNN_WxH_modoXXXXXX`, con su modo de repetición/espejo).

No hace falta volver a traducir.

## 0.4.14: ¿culling o geometría?

La textura del ojo (textura 6, 32x128, espejo en S y T) está bien: media
cara con un ojo, opaca. La vista 14 (fracción de la coordenada) muestra que
la malla de esa zona solo se dibuja en la mitad izquierda: la coordenada va
de 0 a 1 una vez y del otro lado aparece la cabeza. La mitad en espejo no se
rasteriza (culling, si es una copia reflejada con la misma cara visible) o
queda detrás de la cabeza.

- `TUNA_NOCULL=1` dibuja todo sin culling (prueba).
- F12, en los lotes iluminados, anota cada draw (primitiva, vértices,
  matriz de posición y su determinante: negativo es un modelo en espejo) y
  el culling y la prueba de profundidad del lote.

No hace falta volver a traducir.

## 0.4.15: la coordenada del ojo

Sin culling (`TUNA_NOCULL=1`) el ojo sigue faltando: no es culling. Los 7
draws de la zona de los ojos usan la matriz de la cabeza (determinante
positivo, sin espejo) y la geometría está completa. La vista 14 muestra que
la coordenada de textura va de 0 a 1 de un lado al otro de la cara: con la
textura en espejo (media cara) debería ir de 0 a 2. Falta un factor 2: la
matriz de textura o la lectura de la coordenada.

F12 anota ahora, por draw iluminado, la matriz de textura del generador 0
(índice y sus dos filas) y la coordenada de los primeros vértices, y el log
avisa si los índices de matriz del CP (0x30/0x40) y de XF (0x1018/0x1019)
difieren al dibujar (el shader usa los de XF).

No hace falta volver a traducir.

## 0.4.16: la escala de las coordenadas de textura (el ojo)

El log de la 0.4.15 resolvió el ojo: en la zona de los ojos la matriz de
textura es la identidad (índice 60) y las coordenadas van de 0 a 1 con el
centro de la cara en 0.5. En la GPU de la Wii la coordenada normalizada se
lleva a texeles con la escala de su generador (registros SU_SSIZE/TSIZE, BP
0x30..0x3F, tamaño menos 1), y se muestrea con el tamaño de la textura. Casi
siempre son iguales; aquí el juego pone la escala al doble del ancho de la
textura (media cara, 32 de ancho, en espejo): la coordenada efectiva va de 0
a 2 y el espejo arma la otra mitad con el otro ojo.

Tuna ignoraba esa escala. Ahora, como Dolphin, cada muestreo usa
`coordenada x escala del generador / tamaño de la textura` (`suUv` en el
shader, `PixelState::tcScale`), también en las texturas indirectas. Si el
registro no se escribió (0) se usa la coordenada tal cual.

El log también mostró que los índices de matriz de textura del CP y de XF
pueden diferir (texgens 1 y 2); el shader sigue usando los de XF, como
Dolphin.

Los shaders cambian (la caché se rehace). No hace falta volver a traducir.

## 0.4.17: esperas más largas y el formato de la coordenada del ojo

Con la 0.4.16 el ojo sigue igual (la escala SU no era el factor 2) y dos
iconos de vehículos volvieron a salir negros: con la caché de shaders
rehaciéndose en segundo plano el renderer va muy lento, y las esperas de la
0.4.12 (2 s del juego, 250 ms de la preparación) se agotaban y se tiraban
cuadros con copias. Ahora son 10 s y 5 s, y el log avisa si se agotan.

F12 anota además, para los draws con normal y coordenada 0 (con la caché de
display lists apagada mientras tanto, para que cada draw pase por el
grabador), el formato de vértice: VAT, tipo, formato y fracción de la
coordenada 0 y el bit de "dequant". Y en los draws iluminados, la escala SU
del generador 0 y el tamaño de la textura del mapa 0.

No hace falta volver a traducir.

## 0.5.0: compilar para la consola

Se pasa a la RG35XX H; lo que queda del render (el ojo) se sigue allá.

`scripts/build_aarch64.sh` (Docker ARM64, como Tuna Galaxy):

- la compilación vive en el volumen de Docker `tuna-kart-aarch64` (emulando
  ARM, miles de objetos en C: a través de WSL eran muchísimo más lentos); al
  final se copian a `build-aarch64/` el ejecutable `tunakart` (con símbolos),
  `dsp_coef.bin`, `cacert.pem` y `wii_bootstrap/`;
- los shards del juego traducido (las compilaciones que comen memoria) van en
  su propio grupo de Ninja: 1 por cada 3 GB que tenga Docker
  (`SHARD_JOBS=n` para cambiarlo, `JOBS=n` para el total);
- `TUNA_LIMPIAR=1` borra el volumen y empieza de cero.

`scripts/deploy_knulli.ps1` copia por Samba a `\\KNULLI\share\roms\ports`
por omisión (`-Ports` para otra ruta, `-Datos C:\MKWii\DATA` para el disco).

`.gitattributes`: los `.sh` siempre con LF (el lanzador corre en la consola).

## Lo que falta

- Primera prueba en la consola: que arranque, el log del lanzador
  (`tunakart/launcher.log`) y los fps.
- El ojo de los personajes (en la consola, con F12 no: con R3 y `TUNA_DEBUG`).
- Rendimiento en la Mali-G31.
