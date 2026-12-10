"""Quita de un game.toml las rutas a los discos del jugador (`disc` / `discs` en [game]).

El launcher escribe ahí los discos de cada jugador al instalar, así que en el repo y en
el zip esas líneas no van: son rutas de una PC concreta.

Uso:
  python tools/strip_discs.py games/sf1/game.toml     # limpia el archivo en su lugar
  python tools/strip_discs.py < game.toml > limpio    # filtro (stdin -> stdout)

Como filtro de git (lo instala tools/setup_dev.sh): el game.toml de tu copia local
conserva tus discos, pero lo que se commitea va sin ellos.
"""
import re
import sys

MARK = "# disc / discs: los escribe el launcher con los discos del jugador"


def strip(text: str) -> str:
    out, in_game, skip = [], False, False
    for line in text.splitlines():
        t = line.split("#", 1)[0].strip()
        if skip:
            skip = "]" not in t
            continue
        if t.startswith("["):
            in_game = t == "[game]"
        elif in_game and re.match(r"discs?\s*=", t):
            if t.startswith("discs") and "[" in t and "]" not in t:
                skip = True
            out.append(MARK)
            continue
        elif line.strip() == MARK:
            continue   # no duplicar la marca si el archivo ya estaba limpio
        out.append(line)
    return "\n".join(out) + "\n"


def main() -> None:
    if len(sys.argv) > 1:
        p = sys.argv[1]
        with open(p, encoding="utf-8") as f:
            text = f.read()
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(strip(text))
    else:
        data = sys.stdin.buffer.read().decode("utf-8")
        sys.stdout.buffer.write(strip(data).encode("utf-8"))


if __name__ == "__main__":
    main()
