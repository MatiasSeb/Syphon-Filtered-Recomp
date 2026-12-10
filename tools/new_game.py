#!/usr/bin/env python3
"""Crea games/<id>/ con la New Project Layout de PSXRecomp, sin git ni submódulos propios.

Replica los pasos de psxrecomp/tools/new_project_layout/setup_project.ps1 (plantillas +
probe_disc.py + sync_symbols.py), pero el proyecto del juego apunta a los submódulos de la
raíz de la colección (../../psxrecomp y ../../recomp-ui) en vez de clonar los suyos.

Uso:
    python tools/new_game.py --id sf1 --name "Syphon Filter" --cue "<carpeta de tus discos>/Syphon Filter (USA) (v1.1).cue"
    (SF2: --cue del disco 1 y --extra-disc con el disco 2)
"""
from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NPL = ROOT / "psxrecomp" / "tools" / "new_project_layout"
TPL = NPL / "templates"
PY = sys.executable

TEMPLATES = [
    ("CMakeLists.txt.in", "CMakeLists.txt"),
    ("game.toml.in", "game.toml"),
    ("game_options.toml.in", "game_options.toml"),
    ("codegen_setup.c.in", "codegen_setup.c"),
    ("codegen_setup.h.in", "codegen_setup.h"),
    ("symbols.toml.in", "symbols.toml"),
]

# Bloques CMake: recomp-ui sí, wizard sí (selector de disco), netplay no (1 jugador).
BLOCKS = {
    "RECOMP_UI_CMAKE_BLOCK": "# recomp-ui: submódulo en la raíz de la colección (RECOMP_UI_ROOT).",
    "NETPLAY_CMAKE_BLOCK": "# Netplay desactivado (juego de 1 jugador).",
    "WIZARD_CMAKE_BLOCK": 'set(PSX_SETUP_WIZARD ON CACHE BOOL\n'
                          '    "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)',
    "BOXART_CMAKE_ARG": '    # LAUNCHER_BOXART "${CMAKE_CURRENT_SOURCE_DIR}/launcher_assets/img/boxart.tga"',
    "APP_ICON_CMAKE_ARG": '    APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/psxrecomp.ico"',
    "CODEGEN_SETUP_ARG": '    CODEGEN_SETUP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/codegen_setup.c"',
}

CMAKE_ROOTS = '''set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../psxrecomp" CACHE PATH
    "Path to psxrecomp (submódulo en la raíz de la colección)")
set(RECOMP_UI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../recomp-ui" CACHE PATH
    "Path to recomp-ui (submódulo en la raíz de la colección)")
'''


def run(*args: str, cwd: Path | None = None) -> None:
    print("  $", " ".join(args))
    subprocess.run(list(args), cwd=cwd, check=True)


def fill(src: Path, dst: Path, tokens: dict[str, str], blockdir: Path) -> None:
    args = [PY, "-I", str(NPL / "fill_tokens.py"), str(src), str(dst)]
    for k, v in tokens.items():
        args += ["--set", f"{k}={v}"]
    for k, v in BLOCKS.items():
        f = blockdir / f"{k}.txt"
        f.write_text(v, encoding="utf-8")
        args += ["--set-file", f"{k}={f}"]
    subprocess.run(args, check=True)


def toml_str(text: str, key: str) -> str:
    m = re.search(rf'^{key}\s*=\s*"([^"]+)"', text, re.M)
    return m.group(1) if m else ""


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--id", required=True, help="sf1 / sf2 / sf3")
    ap.add_argument("--name", required=True, help="nombre visible del juego")
    ap.add_argument("--cue", required=True, type=Path)
    ap.add_argument("--extra-disc", action="append", default=[], type=Path)
    ap.add_argument("--year", default="")
    ap.add_argument("--force", action="store_true", help="sobrescribir games/<id> si existe")
    a = ap.parse_args()

    dst = ROOT / "games" / a.id
    if dst.exists() and any(dst.iterdir()) and not a.force:
        sys.exit(f"{dst} ya existe (usa --force)")
    for d in ("seeds", "disc", "tools", "assets", "launcher_assets/img", "mods/preloaded/packages"):
        (dst / d).mkdir(parents=True, exist_ok=True)
    blockdir = dst / ".scaffold_blocks"
    blockdir.mkdir(exist_ok=True)

    title = f"{a.name} Recompiled"
    tokens = {
        "PROJECT_CMAKE_NAME": a.id,
        "WINDOW_TITLE": title,
        "BOOT_EXE": "SLUS_01234",
        "GAME_NAME": a.name,
        "ENV_PREFIX": a.id.upper(),
        "EXE_BASENAME": a.id,
        "ZIP_PREFIX": a.id,
        "GITHUB_OWNER": "local",
        "GITHUB_REPO": a.id,
        "DISC_HINT": f"your legally owned {a.name} disc",
        "GAME_TITLE": title,
        "PLAYERS": "1",
        "DESCRIPTION": "-",
        "PUBLISHER": "-",
        "YEAR": a.year or "-",
        "REGION": "USA",
        "ENTRY_PC": "0x80010000",
        "NETPLAY_RUNTIME_ARG": "    # ENABLE_NETPLAY_IF_PRESENT",
        "NETPLAY_LOBBY_URL_ARG": "    # NETPLAY_LOBBY_URL",
        "WIZARD_RUNTIME_ARG": "    ENABLE_SETUP_WIZARD",
    }

    print("== Plantillas")
    for src, out in TEMPLATES:
        fill(TPL / src, dst / out, tokens, blockdir)
    shutil.copy2(NPL / "sync_symbols.py", dst / "tools" / "sync_symbols.py")
    for icon in ("psxrecomp.ico", "psxrecomp.png", "psxrecomp.svg"):
        p = ROOT / "psxrecomp" / "assets" / icon
        if p.exists():
            shutil.copy2(p, dst / "assets" / icon)

    print("== Probe del disco")
    cue = a.cue.resolve()
    probe = [PY, "-I", str(NPL / "probe_disc.py"), str(cue),
             "--json-out", str(dst / "disc_probe.json"),
             "--write-game-toml", str(dst / "game.toml"),
             "--write-catalog", str(dst / "catalog_identity.json"),
             "--write-seeds", str(dst / "seeds" / "ghidra_funcs.txt"),
             "--write-boot-exe", str(dst / "disc"),
             "--disc-rel", cue.as_posix(),
             "--out-dir", "disc",
             "--players", "1",
             "--display-name", a.name,
             "--region", "USA"]
    if a.year:
        probe += ["--year", a.year]
    for extra in a.extra_disc:
        probe += ["--extra-disc", str(extra.resolve())]
    run(*probe)

    gt = (dst / "game.toml").read_text(encoding="utf-8")
    boot, entry = toml_str(gt, "boot_exe"), toml_str(gt, "entry_pc")
    if boot:
        tokens["BOOT_EXE"] = boot
    if entry:
        tokens["ENTRY_PC"] = entry
    for src, out in (("CMakeLists.txt.in", "CMakeLists.txt"), ("codegen_setup.c.in", "codegen_setup.c"),
                     ("symbols.toml.in", "symbols.toml")):
        fill(TPL / src, dst / out, tokens, blockdir)

    # Apuntar a los submódulos de la raíz.
    cm = (dst / "CMakeLists.txt").read_text(encoding="utf-8")
    cm = re.sub(r'set\(PSXRECOMP_ROOT "\$\{CMAKE_CURRENT_SOURCE_DIR\}/psxrecomp" CACHE PATH\n\s*"Path to psxrecomp"\)\n',
                lambda _: CMAKE_ROOTS, cm, count=1)
    if "../../psxrecomp" not in cm:
        sys.exit("no pude reescribir PSXRECOMP_ROOT en CMakeLists.txt (¿cambió la plantilla?)")
    (dst / "CMakeLists.txt").write_text(cm, encoding="utf-8", newline="\n")

    # psxrecomp_cli.py asume <proyecto>/psxrecomp y <proyecto>/recomp-ui (escribe ahí la copia
    # del BIOS y su C generado). Junctions de Windows a los submódulos de la raíz: una sola
    # copia del framework para los tres juegos y sin admin.
    print("== Junctions a los submódulos de la raíz")
    for sub in ("psxrecomp", "recomp-ui"):
        link = dst / sub
        if not link.exists():
            subprocess.run(["cmd", "/c", "mklink", "/J", str(link), str(ROOT / sub)], check=True)

    print("== Símbolos")
    run(PY, "-I", "tools/sync_symbols.py", "--game", a.name, cwd=dst)
    shutil.rmtree(blockdir, ignore_errors=True)
    print(f"OK: {dst}  (boot_exe={boot}, entry_pc={entry})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
