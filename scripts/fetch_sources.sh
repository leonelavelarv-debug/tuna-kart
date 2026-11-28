#!/usr/bin/env bash
# Baja WiiCompiled (fork VR de iChris4) y arma dos copias:
#   third_party/wiicompiled        tal cual, fijado al commit del inventario
#   third_party/wiicompiled-tuna   con la capa GX de Tuna en lugar de Aurora
# No trae nada de Nintendo.
#   bash scripts/fetch_sources.sh
#   WIICOMPILED_REF=main bash scripts/fetch_sources.sh   # lo último (sin garantías)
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
# Sin Aurora: fuera la capa GX que la usaba, dentro la de Tuna.
rm -rf "$DST/runtime/src/hle/gx"
cp -r "$ROOT/wiicompiled_overlay/." "$DST/"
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
