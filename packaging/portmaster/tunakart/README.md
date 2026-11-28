# Tuna Kart en la consola

Carpeta `ports/tunakart/`:

| Qué | De dónde |
|---|---|
| `tunakart` | el ejecutable, de `scripts/build_aarch64.sh` en tu PC |
| `dsp_coef.bin`, `cacert.pem`, `wii_bootstrap/` | salen junto al ejecutable al compilar |
| `data/sys/`, `data/files/` | TU disco de Mario Kart Wii extraído (Dolphin: Propiedades → Sistema de archivos → Extraer todo) |
| `env.txt` | opcional, ver `env.ejemplo.txt` |

Al arrancar, el lanzador crea `portable.txt` y `UserData/Config.toml` (con la
ruta del disco). Partidas, caché y logs del runtime quedan en `UserData/`;
la caché de shaders de Tuna en `cache/`; el log del lanzador en
`launcher.log`. Si el juego se cierra, el informe está en `UserData/Logs/`.

Controles (mando de GameCube): A abajo → A, B derecha → B, X izquierda → X,
Y arriba → Y, L1 → L, R1/R2 → R, L2 y Select → Z, Start, cruceta, stick
izquierdo → stick, stick derecho → C-stick.
