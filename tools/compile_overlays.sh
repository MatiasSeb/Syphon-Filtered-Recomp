#!/usr/bin/env bash
# Compila a nativo (gcc) los overlays capturados al jugar un juego de la colección
# (overlay_captures.json + historial .d del build). Excluye la RAM del kernel (< 0x10000):
# compilarla rompió el arranque de SF1 (games/sf1/NOTES.md, crash 3).
# Uso (desde la raíz del repo): bash tools/compile_overlays.sh sf1|sf2|sf3 [build-dir]
set -euo pipefail
GAME="${1:?uso: compile_overlays.sh <sf1|sf2|sf3> [build-dir]}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/games/$GAME"
BUILD="${2:-build-debugtools}"
CAPS="$BUILD/overlay_captures.game.json"
"$ROOT/tools/mingw.sh" python - "$BUILD" "$CAPS" <<'PY'
import json, glob, sys
build, out_path = sys.argv[1], sys.argv[2]
recs = []
for f in [f"{build}/overlay_captures.json"] + glob.glob(f"{build}/overlay_captures.json.d/*.json"):
    try:
        d = json.load(open(f))
    except (OSError, ValueError):
        continue
    recs += [r for r in (d if isinstance(d, list) else [d]) if isinstance(r, dict) and "load_addr" in r]
seen, out = set(), []
for r in recs:
    if int(r["load_addr"], 16) & 0x1FFFFFFF < 0x10000:
        continue
    key = (r["load_addr"], r["bytes_b64"], tuple(r.get("executed_pcs", [])))
    if key not in seen:
        seen.add(key); out.append(r)
json.dump(out, open(out_path, "w"))
print(f"{len(recs)} capturas -> {len(out)} regiones de juego unicas")
PY
"$ROOT/tools/mingw.sh" python psxrecomp/tools/compile_overlays.py --captures "$CAPS" \
  --game-toml game.toml \
  --recompiler "$ROOT/build-recompiler/psxrecomp-game.exe" \
  --runtime-include psxrecomp/runtime/include --out-dir "$BUILD/cache" \
  --gcc C:/msys64/mingw64/bin/gcc.exe | grep -A5 "SHARD BUILD SUMMARY"
