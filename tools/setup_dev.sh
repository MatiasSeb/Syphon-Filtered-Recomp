#!/usr/bin/env bash
# Prepara un clon del repo para desarrollo (una sola vez por clon):
#  - filtro de git "nodiscs": tu games/*/game.toml conserva las rutas a tus discos
#    (las escribe el launcher), pero lo que se commitea va sin ellas.
# Uso (desde la raíz del repo): bash tools/setup_dev.sh
set -euo pipefail
cd "$(dirname "$0")/.."
git config filter.nodiscs.clean "tools/mingw.sh python -I tools/strip_discs.py"
git config filter.nodiscs.smudge cat
echo "Filtro nodiscs instalado en $(pwd)/.git/config"
