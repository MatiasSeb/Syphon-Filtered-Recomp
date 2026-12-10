#!/usr/bin/env bash
# Aplica los cambios locales del proyecto sobre el submódulo psxrecomp (fork Alexbeav,
# c3cf19ad). Son fixes genéricos del runtime (mouse_camera, BIOS HLE, servidor de
# depuración...) que todavía no están upstream; ver patches/psxrecomp/README.md.
#
#   bash tools/apply_psxrecomp_patch.sh          # aplicar (idempotente)
#   bash tools/apply_psxrecomp_patch.sh --revert # quitar
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SUB="$ROOT/psxrecomp"
cd "$SUB"
for p in "$ROOT"/patches/psxrecomp/*.patch; do
    name="$(basename "$p")"
    if [[ "${1:-}" == "--revert" ]]; then
        if git apply --check -R "$p" 2>/dev/null; then
            git apply -R "$p" && echo "revertido: $name"
        else
            echo "no estaba aplicado: $name"
        fi
    elif git apply --check -R "$p" 2>/dev/null; then
        echo "ya aplicado: $name"
    else
        git apply "$p" && echo "aplicado: $name"
    fi
done
