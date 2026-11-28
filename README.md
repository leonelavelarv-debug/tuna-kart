# Tuna Kart

Mario Kart Wii nativo en la Anbernic RG35XX H (KNULLI, PortMaster), sobre la
recompilación estática de WiiCompiled, con la GPU de Tuna en lugar de Aurora.
Independiente del repo `tuna`: el código que viene de ahí está copiado.

No contiene nada de Nintendo: el juego se traduce en tu PC desde tu disco.

## Estado

| Fase | Qué | Estado |
|---|---|---|
| 1 | Tuna GX como biblioteca (intérprete, grabador, renderer GLES) | hecha, con prueba |
| 2 | Runtime de WiiCompiled sin Aurora, con el pipe GX hacia Tuna | en curso: capa GX lista ([docs/fase2.md](docs/fase2.md)) |
| 3 | Frontend de Tuna (SDL2 + GLES) | pendiente |
| 4 | Mandos y audio con SDL2 | pendiente |
| 5 | Compilación aarch64, PortMaster, rendimiento | pendiente |

Detalles en [docs/arquitectura.md](docs/arquitectura.md) y lo que hay que
sustituir, medido, en [docs/inventario.md](docs/inventario.md).

## PC (WSL)

```
wsl bash scripts/setup_wsl.sh
wsl bash scripts/fetch_sources.sh
wsl bash scripts/test_x86.sh
wsl bash scripts/translate.sh     # con main.dol y StaticR.rel de tu disco en Assets/
```

Disco: Mario Kart Wii NTSC-U (RMCE01), limpio.
