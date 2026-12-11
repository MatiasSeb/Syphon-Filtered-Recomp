#!/usr/bin/env bash
# Todo en un comando, para desarrollo: parche de psxrecomp, tests, release (launcher + zip)
# y, si das la carpeta de tus discos, genera y compila los 3 juegos como el instalador.
#
#   bash tools/build_all.sh                          # parche + tests + zip
#   bash tools/build_all.sh --discs "D:/mis discos"  # además recompila sf1, sf2 y sf3
#   bash tools/build_all.sh --discs DIR --only-games # solo los juegos
#
# Los .cue se buscan dentro de DIR por nombre (Redump USA). Para otro nombre:
#   SF1_CUE=... SF2_CUE=... SF3_CUE=... bash tools/build_all.sh --discs DIR
# Requiere: MSYS2 MINGW64 (tools/mingw.sh) para el zip, y el toolchain cmake-clang-v1 que
# instala el launcher (~/.local/share/retcomm/toolchains/cmake-clang-v1/latest) para los juegos.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

DISCS=""; ONLY_GAMES=0
while [ $# -gt 0 ]; do
  case "$1" in
    --discs) DISCS="$2"; shift 2;;
    --only-games) ONLY_GAMES=1; shift;;
    -h|--help) sed -n 2,12p "$0"; exit 0;;
    *) echo "opción desconocida: $1" >&2; exit 2;;
  esac
done
[ "$ONLY_GAMES" = 1 ] && [ -z "$DISCS" ] && { echo "--only-games necesita --discs" >&2; exit 2; }

if [ "$ONLY_GAMES" = 0 ]; then
  echo "== parche + tests"
  bash tools/apply_psxrecomp_patch.sh
  M="$ROOT/tools/mingw.sh"
  "$M" cmake -S . -B build-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DSFC_BUILD_TESTS=ON
  "$M" cmake --build build-tests
  "$M" ctest --test-dir build-tests --output-on-failure
  echo "== release"
  bash tools/build_release.sh
fi

[ -z "$DISCS" ] && exit 0
[ -d "$DISCS" ] || { echo "no existe la carpeta de discos: $DISCS" >&2; exit 1; }

TC="$HOME/.local/share/retcomm/toolchains/cmake-clang-v1/latest"
[ -x "$TC/python/python.exe" ] || { echo "falta el toolchain en $TC (instala un juego con el launcher una vez)" >&2; exit 1; }

find_cue() {  # $1 = override, $2 = patrón
  if [ -n "$1" ]; then echo "$1"; return; fi
  find "$DISCS" -iname "$2" -print -quit
}

# Entorno limpio: solo el toolchain. Las variables de MSYS2 rompen los headers de libc++.
run_clean() {
  env -u MSYSTEM -u CC -u CXX -u CPATH -u C_INCLUDE_PATH -u CPLUS_INCLUDE_PATH \
      -u PKG_CONFIG_PATH -u MSYSTEM_PREFIX -u MINGW_PREFIX \
      PATH="$TC/bin:$TC/python:/c/Windows/System32:/c/Windows" PYTHONUTF8=1 "$@"
}

fail=0
for g in sf1 sf2 sf3; do
  case $g in
    sf1) exe="Syphon Filter Recompiled";   cue="$(find_cue "${SF1_CUE:-}" 'Syphon Filter (USA)*.cue')";;
    sf2) exe="Syphon Filter 2 Recompiled"; cue="$(find_cue "${SF2_CUE:-}" 'Syphon Filter 2 (USA) (Disc 1).cue')";;
    sf3) exe="Syphon Filter 3 Recompiled"; cue="$(find_cue "${SF3_CUE:-}" 'Syphon Filter 3 (USA)*.cue')";;
  esac
  if [ -z "$cue" ]; then echo "== $g: no encontré el .cue en $DISCS (usa ${g^^}_CUE=...)"; fail=1; continue; fi
  build="$ROOT/games/$g/build-release"
  # Un CMakeCache de otro compilador (p. ej. MSYS2) no se puede reusar.
  if [ -f "$build/CMakeCache.txt" ] && ! grep -q "cmake-clang-v1" "$build/CMakeCache.txt"; then
    rm -rf "$build/CMakeCache.txt" "$build/CMakeFiles"
  fi
  echo "== $g ($(date +%T)): $cue"
  log="$ROOT/games/$g/build_all.log"
  if run_clean "$TC/python/python.exe" psxrecomp/psxrecomp_cli.py rebuild \
       --project-root "$ROOT/games/$g" --config "$ROOT/games/$g/game.toml" \
       --build-dir "$build" --target psx-runtime --exe-basename "$exe" --disc "$cue" --no-pgo --cmake-extra=-DPSX_PGXP_VARIANT=ON \
       > "$log" 2>&1 &&
     run_clean "$TC/python/python.exe" psxrecomp/psxrecomp_cli.py rebuild \
       --project-root "$ROOT/games/$g" --config "$ROOT/games/$g/game.toml" \
       --build-dir "$build" --target psx-runtime-pgxp --exe-basename "$exe" --disc "$cue" --no-pgo --cmake-extra=-DPSX_PGXP_VARIANT=ON \
       >> "$log" 2>&1; then
    echo "   listo ($(date +%T))"
  else
    echo "   FALLÓ: mira $log"; tail -5 "$log"; fail=1
  fi
done
exit $fail
