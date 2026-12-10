"""Arma las notas de un release de GitHub.

Toma la plantilla tools/release/NOTAS_RELEASE.md y le pone:
  {{VERSION}}     -> la versión (sin la "v")
  {{NOVEDADES}}   -> la sección "## vVERSION" de CHANGELOG.md (como en Killer Instinct)

  python tools/release_notes.py 0.1.0 > notes.md

Falla si CHANGELOG.md no tiene la sección de esa versión: así no sale un release sin
decir qué cambió.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def changelog_section(text: str, version: str) -> str:
    m = re.search(rf"^## v{re.escape(version)}\b[^\n]*\n(.*?)(?=^## |\Z)", text, re.M | re.S)
    if not m or not m.group(1).strip():
        sys.exit(f"CHANGELOG.md no tiene la sección '## v{version}' (o está vacía)")
    return m.group(1).strip()


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit("uso: release_notes.py <versión>")
    version = sys.argv[1].lstrip("v")
    tpl = (ROOT / "tools/release/NOTAS_RELEASE.md").read_text(encoding="utf-8")
    tpl = re.sub(r"\A<!--.*?-->\s*", "", tpl, flags=re.S)   # comentario para quien edita
    news = changelog_section((ROOT / "CHANGELOG.md").read_text(encoding="utf-8"), version)
    out = tpl.replace("{{NOVEDADES}}", news).replace("{{VERSION}}", version)
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdout.write(out)


if __name__ == "__main__":
    main()
