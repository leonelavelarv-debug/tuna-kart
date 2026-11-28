#!/usr/bin/env bash
# Traduce TU disco de Mario Kart Wii (NTSC-U, RMCE01) a C++ con el traductor
# de WiiCompiled, sobre la copia con la capa GX de Tuna. Corre en la PC.
# Antes: copia main.dol y StaticR.rel del disco a
#   third_party/wiicompiled-tuna/Assets/  (ver docs/fase2.md)
#   bash scripts/translate.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WS="$ROOT/third_party/wiicompiled-tuna"
PROJECT="${TUNA_KART_PROJECT:-$WS/projects/mkwii-ntsc-u/recomp.yml}"
[ -f "$WS/Assets/main.dol" ] || { echo "falta $WS/Assets/main.dol"; exit 1; }
[ -f "$WS/Assets/StaticR.rel" ] || { echo "falta $WS/Assets/StaticR.rel"; exit 1; }
command -v dotnet >/dev/null || { echo "falta .NET 8 (scripts/setup_wsl.sh)"; exit 1; }

dotnet build "$WS/translator/src/Translator.Cli/Translator.Cli.csproj" -c Release -v quiet
DLL="$WS/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll"
translator() { (cd "$WS" && dotnet "$DLL" "$@"); }
THREADS=$(nproc); [ "$THREADS" -gt 16 ] && THREADS=16

GEN="$WS/generated"
mkdir -p "$GEN" "$WS/build/base"
ENTRY=$(awk '/entry_points:/{f=1;next} f&&/- 0x/{print $2; exit}' "$PROJECT")
echo "== traduciendo desde $ENTRY ($(basename "$(dirname "$PROJECT")"), $THREADS hilos)"
translator translate-recursive "$ENTRY" --project "$PROJECT" \
  --outdir "$GEN/functions" --output-metadata "$GEN/base_translation_output.json" \
  --production-source-bundle "$GEN/base_translation_sources.bin" \
  --no-function-files --prune-stale --threads "$THREADS"
translator emit-base-manifest --project "$PROJECT" --out "$WS/build/base" \
  --functions-dir "$GEN/functions" --translation-output-metadata "$GEN/base_translation_output.json" --region E
translator generate-data-init --project "$PROJECT"
translator emit-build-shards --project "$PROJECT" --base-metadata "$GEN/base_translation_output.json" \
  --base-functions-dir "$GEN/functions" --native-source-dir "$WS/runtime/src" --out "$GEN/build_shards"
echo "== listo: $GEN (no lo subas a GitHub: es código derivado de tu disco)"
