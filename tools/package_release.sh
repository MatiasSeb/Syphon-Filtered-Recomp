#!/usr/bin/env bash
# Arma el release de Syphon Filter Recomped: dist/SyphonFilterRecomped/ + .zip.
#
# Modelo "setup-host" de PSXRecomp (psxrecomp/docs/GAME_PROJECT_SETUP.md): el zip NO trae
# código generado de los juegos, ni discos, ni BIOS, ni builds. Trae el launcher, los
# proyectos de los juegos (game.toml, plugins, mods...), psxrecomp/ (con nuestro parche) y
# recomp-ui/ en fuente, y los emitters precompilados. El launcher del jugador baja el
# toolchain portable, genera desde su disco y compila (botón INSTALAR).
#
#   bash tools/package_release.sh            # usa la versión de VERSION
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
VERSION="$(tr -d ' \r\n' < VERSION)"
NAME="SyphonFilterRecomped"
DIST="$ROOT/dist"
OUT="$DIST/$NAME"
MINGW_BIN="${MINGW_BIN:-/c/msys64/mingw64/bin}"

echo "== Syphon Filter Recomped $VERSION"
rm -rf "$OUT" "$DIST/$NAME-$VERSION.zip" "$DIST/$NAME-v$VERSION-windows-x64.zip"
mkdir -p "$OUT"

# 1. Launcher (compilado) + archivos de la raíz
LB="$ROOT/launcher/build"
[[ -f "$LB/$NAME.exe" ]] || { echo "falta $LB/$NAME.exe: compila el launcher primero"; exit 1; }
cp "$LB/$NAME.exe" "$OUT/"
cp -r "$LB/fonts" "$LB/res" "$OUT/"
cp collection.toml VERSION "$OUT/"
cp LICENSE "$OUT/LICENSE.txt"
cp THIRD_PARTY.md "$OUT/THIRD-PARTY-NOTICES.txt"
cp tools/release/LEEME.txt "$OUT/LEEME.txt"
cp CHANGELOG.md "$OUT/CHANGELOG.txt"

# 2. Framework en fuente: solo archivos versionados (con el parche aplicado en el árbol).
copy_tracked() {   # $1 = carpeta con repo git, $2 = regex de rutas a excluir
    local src="$1" skip="$2"
    mkdir -p "$OUT/$src"
    (cd "$src" && git ls-files --recurse-submodules | grep -vE "$skip" | tar -cf - -T -) |
        tar -xf - -C "$OUT/$src"
}
bash tools/apply_psxrecomp_patch.sh >/dev/null
copy_tracked psxrecomp '^(accuracy|lab|\.github)/'
copy_tracked recomp-ui '^(\.github|tests|test_data)/'

# OpenBIOS ya recompilado (OpenBIOS es MIT; los tres juegos usan bios_config OpenBIOS).
# NUNCA los SCPH*: salen de la BIOS de Sony.
mkdir -p "$OUT/psxrecomp/generated"
cp psxrecomp/generated/OpenBIOS_full.c psxrecomp/generated/OpenBIOS_dispatch.c    psxrecomp/generated/OpenBIOS.emitter.sha psxrecomp/generated/OpenBIOS_skipped_functions.json    "$OUT/psxrecomp/generated/"

# Emitters precompilados (psxrecomp_cli los busca en recompiler/build) + DLLs de MinGW.
EM="$OUT/psxrecomp/recompiler/build"
mkdir -p "$EM"
for e in psxrecomp-game psxrecomp-bios psxrecomp-analyze; do
    cp "$ROOT/build-recompiler/$e.exe" "$EM/"
done
for d in libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll; do
    cp "$MINGW_BIN/$d" "$EM/"
done

# 3. Proyectos de los juegos: lo que iría al repo (respeta .gitignore).
for g in sf1 sf2 sf3; do
    git ls-files --cached --others --exclude-standard "games/$g" |
        grep -vE '/install.log$|^games/[^/]+/psxrecomp/' |   # psxrecomp: junction de dev
        tar -cf - -T - | tar -xf - -C "$OUT"
    # Sin rutas de esta PC: el launcher escribe los discos del jugador al instalar.
    "$ROOT/tools/mingw.sh" python -I "$ROOT/tools/strip_discs.py" "$OUT/games/$g/game.toml"
done

# 4. Revisiones: nada del disco, nada personal, nada generado.
echo "== revisando el paquete"
bad=0
# (psxrecomp trae sus propias fuentes "generated/" de rabbitizer y memory cards sintéticas
#  de sus tests: lo que viene del juego se revisa en games/.)
if { find "$OUT" ! -path "$OUT/psxrecomp/bios/openbios.bin" \( -iname '*.bin' -o -iname '*.cue' -o -iname '*.iso' -o -iname '*.chd' -o \
                    -iname 'overlay_captures.json' -o \( -iname 'SCPH*' ! -iname '*.toml' \) \) -print
     find "$OUT/psxrecomp/generated" -iname 'SCPH*' -print
     find "$OUT/games" -mindepth 2 -maxdepth 2 -name psxrecomp -print   # junction de dev
     find "$OUT/games" \( -iname '*.mcd' -o -path '*/generated/*' -o -path '*/build-*/*' -o \
                          -path '*/saves/*' -o -path '*/disc/*' \) -print; } | grep .; then
    echo "!! archivos prohibidos en el paquete"; bad=1
fi
if grep -rIl --exclude='*.md' -e 'E:/syphon' -e 'E:\\syphon' -e 'C:/Users/' -e 'C:\\Users\\' \
        "$OUT/games" "$OUT/collection.toml" "$OUT/LEEME.txt" 2>/dev/null | grep .; then
    echo "!! rutas de esta PC en el paquete"; bad=1
fi
[[ $bad == 0 ]] || exit 1

# 5. Zip
"$ROOT/tools/mingw.sh" python -I - "$DIST" "$NAME" "$VERSION" <<'PY'
import os, sys, zipfile
dist, name, ver = sys.argv[1:4]
src = os.path.join(dist, name)
zp = os.path.join(dist, f"{name}-v{ver}-windows-x64.zip")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for base, _, files in os.walk(src):
        for f in files:
            full = os.path.join(base, f)
            z.write(full, os.path.relpath(full, dist))
print(f"{zp}  {os.path.getsize(zp) / 1e6:.1f} MB")
PY
echo "RELEASE OK"
