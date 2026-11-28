# Tuna Kart

Mario Kart Wii nativo en la Anbernic RG35XX H (KNULLI, PortMaster), sobre la
recompilación estática de WiiCompiled, con la GPU de Tuna en lugar de Aurora.
Independiente del repo `tuna`: el código que viene de ahí está copiado.

No contiene nada de Nintendo: el juego se traduce en tu PC desde tu disco.

## Estado

| Fase | Qué | Estado |
|---|---|---|
| 1 | Tuna GX como biblioteca (intérprete, grabador, renderer GLES) | hecha, igual a Tuna 0.2.27 |
| 2 | Runtime de WiiCompiled sin Aurora (ni `aurora-main`) | hecha (0.4.0); con el juego llega al título en x86 (0.4.4) |
| 3 | Frontend de Tuna (render en el hilo principal, juego en el suyo) | hecho; ~59 fps en WSLg con llvmpipe (0.4.4) |
| 4 | Mandos, teclado y audio con SDL2 | hechos (teclado en 0.4.5, ver [docs/fase2.md](docs/fase2.md)) |
| 5 | aarch64 (Docker), PortMaster, rendimiento | scripts y paquete listos; falta compilar y probar |

Qué funciones de Tuna Galaxy tiene y cuáles no aplican: [docs/tuna.md](docs/tuna.md).

Detalles en [docs/arquitectura.md](docs/arquitectura.md) y lo que hay que
sustituir, medido, en [docs/inventario.md](docs/inventario.md).

## PC (WSL)

```
wsl bash scripts/setup_wsl.sh
wsl bash scripts/fetch_sources.sh
wsl bash scripts/test_x86.sh                    # prueba de Tuna GX
wsl env TUNA_AUDIT=1 bash scripts/build_runtime.sh   # el runtime sin juego
wsl bash scripts/translate.sh                   # con main.dol y StaticR.rel de tu disco en Assets/
wsl bash scripts/build_runtime.sh               # runtime + juego traducido -> WiiCompiled
wsl bash scripts/build_aarch64.sh               # para la consola (Docker ARM64) -> build-aarch64/tunakart
powershell -ExecutionPolicy Bypass -File scripts\deploy_knulli.ps1 -Ports K:\roms\ports -Datos D:\MKWii\DATA
```

Después de cada `fetch_sources.sh` que cambie la copia hay que volver a
traducir: el traductor lee las sobrescrituras de `runtime/src`.

Disco: Mario Kart Wii NTSC-U (RMCE01), limpio.

## Cómo está armada la copia para Tuna

`fetch_sources.sh` parte de WiiCompiled fijado a un commit y:

1. borra lo que no va en la consola (`tools/tuna_drop.txt`),
2. copia `wiicompiled_overlay/` (archivos nuevos o sustitutos),
3. aplica `patches/wiicompiled-runtime.patch` (cambios a archivos de WiiCompiled),
4. copia `tuna_gx/` junto a la copia.

Licencia: WiiCompiled es GPLv3; lo que sale de aquí combinado también.
