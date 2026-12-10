#!/usr/bin/env python3
"""Verifica las imágenes de disco de PS1 de la colección.

Lee cada .cue, abre el primer track de datos (MODE2/2352 o MODE1/2048), recorre el ISO9660
hasta SYSTEM.CNF y extrae el ejecutable de arranque (BOOT = cdrom:\\SCUS_942.40;1),
de donde sale el serial (SCUS-94240). Opcionalmente calcula SHA-1 del .bin.

Uso:
    python tools/verify_discs.py --root "<carpeta de tus discos>"
    python tools/verify_discs.py --root "<carpeta de tus discos>" --hash --json

Solo usa la biblioteca estándar. No modifica nada.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from dataclasses import dataclass, asdict
from pathlib import Path

SECTOR_RAW = 2352


@dataclass
class TrackLayout:
    sector_size: int   # bytes por sector en el archivo
    data_offset: int   # offset de los datos de usuario dentro del sector


LAYOUTS = {
    "MODE2/2352": TrackLayout(2352, 24),  # 12 sync + 4 header + 8 subheader
    "MODE1/2352": TrackLayout(2352, 16),  # 12 sync + 4 header
    "MODE1/2048": TrackLayout(2048, 0),
    "MODE2/2336": TrackLayout(2336, 8),
}


@dataclass
class DiscInfo:
    cue: str
    bin: str | None = None
    mode: str | None = None
    boot: str | None = None
    serial: str | None = None
    volume_id: str | None = None
    bin_size: int | None = None
    sha1: str | None = None
    ok: bool = False
    error: str | None = None


def parse_cue(cue_path: Path) -> tuple[Path, str]:
    """Devuelve (ruta del bin del primer track de datos, modo)."""
    current_file: Path | None = None
    for raw in cue_path.read_text(errors="replace").splitlines():
        line = raw.strip()
        m = re.match(r'FILE\s+"?(.+?)"?\s+\w+$', line, re.IGNORECASE)
        if m:
            current_file = cue_path.parent / m.group(1)
            continue
        m = re.match(r"TRACK\s+\d+\s+(\S+)", line, re.IGNORECASE)
        if m and current_file is not None:
            mode = m.group(1).upper()
            if mode in LAYOUTS:
                return current_file, mode
    raise ValueError("no se encontró un track de datos soportado en el .cue")


class Iso:
    def __init__(self, f, layout: TrackLayout):
        self.f = f
        self.layout = layout

    def read_sector(self, lba: int) -> bytes:
        self.f.seek(lba * self.layout.sector_size + self.layout.data_offset)
        data = self.f.read(2048)
        if len(data) != 2048:
            raise ValueError(f"sector {lba} truncado")
        return data

    def read_extent(self, lba: int, size: int) -> bytes:
        out = bytearray()
        n = (size + 2047) // 2048
        for i in range(n):
            out += self.read_sector(lba + i)
        return bytes(out[:size])

    def pvd(self) -> bytes:
        s = self.read_sector(16)
        if s[0] != 1 or s[1:6] != b"CD001":
            raise ValueError("no hay Primary Volume Descriptor ISO9660 en el sector 16")
        return s

    @staticmethod
    def iter_dir(data: bytes):
        pos = 0
        while pos < len(data):
            length = data[pos]
            if length == 0:
                # saltar al siguiente sector
                pos = (pos // 2048 + 1) * 2048
                continue
            rec = data[pos:pos + length]
            lba = int.from_bytes(rec[2:6], "little")
            size = int.from_bytes(rec[10:14], "little")
            name_len = rec[32]
            name = rec[33:33 + name_len].decode("ascii", errors="replace")
            yield name, lba, size
            pos += length

    def find_root_file(self, wanted: str) -> bytes | None:
        pvd = self.pvd()
        root = pvd[156:156 + 34]
        root_lba = int.from_bytes(root[2:6], "little")
        root_size = int.from_bytes(root[10:14], "little")
        root_data = self.read_extent(root_lba, root_size)
        for name, lba, size in self.iter_dir(root_data):
            if name.split(";")[0].upper() == wanted.upper():
                return self.read_extent(lba, size)
        return None


def boot_to_serial(boot: str) -> str | None:
    # cdrom:\SCUS_942.40;1  ->  SCUS-94240
    m = re.search(r"([A-Z]{4})[_-](\d{3})\.(\d{2})", boot.upper())
    if not m:
        return None
    return f"{m.group(1)}-{m.group(2)}{m.group(3)}"


def sha1_file(path: Path) -> str:
    h = hashlib.sha1()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def inspect(cue_path: Path, do_hash: bool) -> DiscInfo:
    info = DiscInfo(cue=str(cue_path))
    try:
        bin_path, mode = parse_cue(cue_path)
        info.bin, info.mode = str(bin_path), mode
        if not bin_path.exists():
            raise FileNotFoundError(f"no existe {bin_path}")
        info.bin_size = bin_path.stat().st_size
        with bin_path.open("rb") as f:
            iso = Iso(f, LAYOUTS[mode])
            info.volume_id = iso.pvd()[40:72].decode("ascii", errors="replace").strip()
            cnf = iso.find_root_file("SYSTEM.CNF")
            if cnf is None:
                raise ValueError("no hay SYSTEM.CNF en la raíz (¿no es un disco de PS1?)")
            for line in cnf.decode("ascii", errors="replace").splitlines():
                key, _, value = line.partition("=")
                if key.strip().upper() == "BOOT":
                    info.boot = value.strip()
                    break
            if not info.boot:
                raise ValueError("SYSTEM.CNF no tiene BOOT")
            info.serial = boot_to_serial(info.boot)
        if do_hash:
            info.sha1 = sha1_file(bin_path)
        info.ok = info.serial is not None
    except Exception as exc:  # noqa: BLE001 - reportar cualquier fallo por disco
        info.error = str(exc)
    return info


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", required=True, help="carpeta con los discos (se busca *.cue recursivo)")
    ap.add_argument("--hash", action="store_true", help="calcular SHA-1 de cada .bin (lento)")
    ap.add_argument("--json", action="store_true", help="salida JSON")
    args = ap.parse_args(argv)

    root = Path(args.root)
    cues = sorted(root.rglob("*.cue"))
    if not cues:
        print(f"no se encontraron .cue bajo {root}", file=sys.stderr)
        return 2

    results = [inspect(c, args.hash) for c in cues]
    if args.json:
        print(json.dumps([asdict(r) for r in results], indent=2, ensure_ascii=False))
    else:
        for r in results:
            status = "OK " if r.ok else "ERR"
            name = Path(r.cue).name
            if r.ok:
                extra = f"  sha1={r.sha1}" if r.sha1 else ""
                print(f"[{status}] {r.serial:<11} {r.volume_id or '':<20} {name}{extra}")
            else:
                print(f"[{status}] {name}: {r.error}")
    return 0 if all(r.ok for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
