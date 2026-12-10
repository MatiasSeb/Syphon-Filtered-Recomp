#!/usr/bin/env bash
# Compila todo lo que va en el zip, desde un clon limpio, y arma el release.
# Lo usa GitHub Actions (.github/workflows/release.yml) y sirve igual en local.
#
#   1. Emitters de psxrecomp (psxrecomp-game/-bios/-analyze) en build-recompiler/
#   2. OpenBIOS recompilado a C (psxrecomp/generated/OpenBIOS_*): MIT, va en el zip.
#      Nunca SCPH*: esos salen de la BIOS de Sony.
#   3. Fuente de SDL3 (versión fijada por psxrecomp) para el launcher
#   4. Launcher (launcher/build/SyphonFilterRecomped.exe)
#   5. tools/package_release.sh -> dist/SyphonFilterRecomped-vX.Y.Z-windows-x64.zip (+ .sha256)
#
# Requiere MSYS2 MINGW64 en C:\msys64 con gcc, cmake, ninja y python (ver tools/mingw.sh).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
M="$ROOT/tools/mingw.sh"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

echo "== 0. parche de psxrecomp"
bash tools/apply_psxrecomp_patch.sh

echo "== 1. emitters"
"$M" cmake -S psxrecomp/recompiler -B build-recompiler -G Ninja -DCMAKE_BUILD_TYPE=Release
"$M" cmake --build build-recompiler --target psxrecomp-game psxrecomp-bios psxrecomp-analyze -j"$JOBS"

echo "== 2. OpenBIOS -> C"
(cd psxrecomp && PSXRECOMP_BIOS_BUILD=../build-recompiler "$M" bash tools/regen_bios.sh --config bios/OpenBIOS.toml)

echo "== 3. SDL3"
SDL3_SRC="$ROOT/.cache/sdl3-src"
bash psxrecomp/tools/ci/prefetch_sdl3.sh --out-dir "$SDL3_SRC"

echo "== 4. launcher"
"$M" cmake -S launcher -B launcher/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DSFC_SDL3_SOURCE_DIR="$(cygpath -m "$SDL3_SRC" 2>/dev/null || echo "$SDL3_SRC")"
"$M" cmake --build launcher/build -j"$JOBS"

echo "== 5. paquete"
bash tools/package_release.sh
VERSION="$(tr -d ' \r\n' < VERSION)"
ZIP="dist/SyphonFilterRecomped-v$VERSION-windows-x64.zip"
(cd dist && sha256sum "$(basename "$ZIP")" > "$(basename "$ZIP").sha256")
cat "$ZIP.sha256"
