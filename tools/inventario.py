#!/usr/bin/env python3
"""Inventario de lo que el runtime de WiiCompiled usa de Aurora/Dawn y SDL3.

Es la lista de trabajo para sustituir Aurora por Tuna: qué funciones de
aurora_* llama cada archivo, qué funciones GX de la API source-level usa la
capa HLE, qué funciones del juego sobrescribe a mano (GX_*_OVERRIDE) y qué usa
de SDL3 (en la consola hay SDL2).
    python3 tools/inventario.py third_party/wiicompiled > docs/inventario.md
"""
import collections
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "third_party/wiicompiled")
rt = root / "runtime"
files = [p for p in rt.rglob("*") if p.suffix in (".cpp", ".h", ".hpp", ".mm", ".c")
         and "third_party" not in p.parts]

def scan(pattern):
    use = collections.defaultdict(set)
    rx = re.compile(pattern)
    for p in files:
        try:
            text = p.read_text(errors="replace")
        except OSError:
            continue
        for m in rx.finditer(text):
            use[m.group(1)].add(str(p.relative_to(rt)))
    return use

aurora = scan(r"\b(aurora_[a-z0-9_]+)\s*\(")
gx = scan(r"\b(GX[A-Z][A-Za-z0-9_]*)\s*\(")
sdl = scan(r"\b(SDL_[A-Za-z0-9_]+)\s*\(")
over = collections.Counter()
over_files = collections.defaultdict(set)
for p in files:
    text = p.read_text(errors="replace")
    for m in re.finditer(r"\b(GX_[A-Z_]*OVERRIDE[A-Z_]*)\(\s*([0-9a-fA-F]{8})\s*,\s*([A-Za-z0-9_]+)", text):
        over[m.group(1)] += 1
        over_files[str(p.relative_to(rt))].add(m.group(3))
inc = scan(r'#include\s*[<"]((?:aurora|dolphin|SDL3)/[^>"]+)[>"]')

def section(title, use, note=""):
    print(f"## {title} ({len(use)})\n")
    if note:
        print(note + "\n")
    byfile = collections.defaultdict(list)
    for name, where in sorted(use.items()):
        byfile[", ".join(sorted(where)[:3]) + (" …" if len(where) > 3 else "")].append(name)
    for where, names in sorted(byfile.items(), key=lambda kv: -len(kv[1])):
        print(f"- `{where}`: {', '.join('`'+n+'`' for n in names)}")
    print()

print("# Inventario: WiiCompiled → Tuna\n")
print(f"Fuente: `{root}` ({len(files)} archivos del runtime).\n")
section("Encabezados de Aurora, Dolphin (API GX de Aurora) y SDL3", inc)
section("Funciones aurora_*", aurora, "Ventana, cuadro, VR, interop Vulkan/D3D12/Metal, imgui: se reemplazan por el frontend de Tuna o se eliminan.")
section("Funciones GX de la API source-level", gx, "Hoy van a Aurora. Con Tuna, el SDK GX original del juego (recompilado) escribe la FIFO y Tuna la interpreta.")
print(f"## Funciones del juego sobrescritas a mano ({sum(over.values())})\n")
for kind, n in over.most_common():
    print(f"- `{kind}`: {n}")
print()
for f, names in sorted(over_files.items(), key=lambda kv: -len(kv[1])):
    print(f"- `{f}`: {len(names)}")
print()
section("Funciones SDL3", sdl, "En KNULLI hay SDL2 (con el driver de video de la Mali): se portan a SDL2.")
