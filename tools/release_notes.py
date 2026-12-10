"""Arma las notas de un release de GitHub.

Toma la plantilla tools/release/NOTAS_RELEASE.md y le pone:
  {{VERSION}}     -> la versión (sin la "v")
  {{NOVEDADES}}   -> la sección "## [VERSION]" de CHANGELOG.md
  {{SHA256}}      -> el SHA-256 del zip

  python tools/release_notes.py 0.1.0 <sha256> > notes.md

Falla si CHANGELOG.md no tiene la sección de esa versión: así no sale un release sin
decir qué cambió.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def changelog_section(text: str, version: str) -> str:
    m = re.search(rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.M | re.S)
    if not m or not m.group(1).strip():
        sys.exit(f"CHANGELOG.md no tiene la sección '## [{version}]' (o está vacía)")
    # Los "### Grupo" del changelog bajan un nivel: en las notas van bajo "## Novedades".
    return re.sub(r"^### (.+)$", r"**\1**", m.group(1).strip(), flags=re.M)


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit("uso: release_notes.py <versión> <sha256>")
    version, sha = sys.argv[1].lstrip("v"), sys.argv[2]
    tpl = (ROOT / "tools/release/NOTAS_RELEASE.md").read_text(encoding="utf-8")
    tpl = re.sub(r"\A<!--.*?-->\s*", "", tpl, flags=re.S)   # comentario para quien edita
    news = changelog_section((ROOT / "CHANGELOG.md").read_text(encoding="utf-8"), version)
    out = tpl.replace("{{NOVEDADES}}", news).replace("{{VERSION}}", version).replace("{{SHA256}}", sha)
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stdout.write(out)


if __name__ == "__main__":
    main()
