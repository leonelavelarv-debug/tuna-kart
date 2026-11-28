#!/usr/bin/env bash
# Baja WiiCompiled (fork VR de iChris4) y arma dos copias:
#   third_party/wiicompiled        tal cual, fijado al commit del inventario
#   third_party/wiicompiled-tuna   con Tuna GX en lugar de Aurora
# No trae nada de Nintendo.
#   bash scripts/fetch_sources.sh
#   WIICOMPILED_REF=main bash scripts/fetch_sources.sh   # lo último (sin garantías)
#
# La copia para Tuna:
#   1. borra lo que no va en la consola (tools/tuna_drop.txt): la capa GX de
#      Aurora, VR, overlay de ajustes, Steam, voz, Discord, Wii Remote real...
#   2. copia el overlay (wiicompiled_overlay/): hle/gx_tuna, mandos y audio
#      con SDL2, encabezados sustitutos, cmake/TunaGx.cmake
#   3. aplica patches/wiicompiled-runtime.patch (main.cpp, vi.cpp, CMake...)
#   4. copia tuna_gx/ (la GPU de Tuna) a third_party/wiicompiled-tuna/tuna_gx
# Hay que volver a traducir (scripts/translate.sh) después de cada
# fetch_sources.sh que cambie la copia: el traductor lee las sobrescrituras
# de runtime/src.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
REF="${WIICOMPILED_REF:-0fba60ec92db4d0c28e0292ddeb6688dc4e25f4c}"
SRC="$ROOT/third_party/wiicompiled"
DST="$ROOT/third_party/wiicompiled-tuna"
mkdir -p "$ROOT/third_party"
if [ ! -d "$SRC/.git" ]; then
  git clone https://github.com/iChris4/Wiicompiled_VR.git "$SRC"
fi
git -C "$SRC" fetch origin
git -C "$SRC" checkout -f "$REF"
git -C "$SRC" reset --hard
echo "WiiCompiled en $(git -C "$SRC" rev-parse --short HEAD) ($(git -C "$SRC" log -1 --format=%cs))"
python3 "$ROOT/tools/inventario.py" "$SRC" > "$ROOT/docs/inventario.md"

# Copia de trabajo para Tuna (se conserva Assets/ y generated/ si ya existían).
mkdir -p "$DST"
rsync -a --delete --exclude .git --exclude /Assets --exclude /generated --exclude '/build*' "$SRC/" "$DST/"

# 1. Fuera lo que no va en la consola.
grep -vE '^[[:space:]]*(#|$)' "$ROOT/tools/tuna_drop.txt" | while read -r rel; do
  rm -rf "${DST:?}/$rel"
done

# 2. Overlay de Tuna.
cp -r "$ROOT/wiicompiled_overlay/." "$DST/"

# 3. Cambios a archivos de WiiCompiled.
for p in "$ROOT"/patches/*.patch; do
  [ -f "$p" ] || continue
  if ! patch -d "$DST" -p1 --forward --batch --quiet < "$p"; then
    echo "ERROR: no se pudo aplicar $(basename "$p") (¿otro commit de WiiCompiled?)"
    exit 1
  fi
  echo "   parche $(basename "$p")"
done

# 4. La GPU de Tuna, junto a la copia (para compilar solo con la copia).
rsync -a --delete "$ROOT/tuna_gx/" "$DST/tuna_gx/"

python3 - "$DST" <<'PY'
import pathlib, sys
root = pathlib.Path(sys.argv[1])
for yml in root.glob("projects/*/recomp.yml"):
    s = yml.read_text()
    s2 = s.replace("    - runtime/src/hle/gx\n", "    - runtime/src/hle/gx_tuna\n")
    if s2 != s:
        yml.write_text(s2)
        print("  ", yml.relative_to(root), "-> hle/gx_tuna")
PY
echo "copia para Tuna: third_party/wiicompiled-tuna"
