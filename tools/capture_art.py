"""Captura arte para el launcher desde el disco del propio usuario.

Arranca el build de diagnóstico (build-debugtools, trae el servidor de depuración en
127.0.0.1:4370) del juego, espera a ciertos frames y guarda capturas en alta resolución
(la superficie supersampleada del renderer). Las imágenes salen del disco del usuario,
quedan en launcher/art/ (gitignored) y nunca van al repo.

Uso (desde la raíz del repo):
  python tools/capture_art.py sf3 --frames 1200,1634,2400          # candidatos
  python tools/capture_art.py sf3 --frames 1634 --pick              # -> launcher/art/sf3.png
  python tools/capture_art.py sf3 --press 1500:start,1700:start --frames 4000   # entrar a jugar

Botones de --press: start, cross, circle, square, triangle, o un número (palabra del pad,
activa en bajo: 0xFFFF menos el bit del botón).
"""
import argparse, json, os, re, shutil, socket, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def call(obj, timeout=30):
    s = socket.create_connection(("127.0.0.1", 4370), timeout=timeout)
    obj.setdefault("id", 1)
    s.sendall((json.dumps(obj) + "\n").encode())
    buf, dec = b"", json.JSONDecoder()
    while True:
        c = s.recv(1 << 20)
        if not c:
            break
        buf += c
        try:
            o, _ = dec.raw_decode(buf.decode("utf-8", "replace").lstrip())
            s.close()
            return o
        except ValueError:
            pass
    return json.loads(buf)


def disc_for(game_dir: Path, build: Path) -> str:
    for f, pat in ((build / "settings.toml", r'^\s*path\s*=\s*"([^"]+\.cue)"'),
                   (game_dir / "game.toml", r'"([^"]+\.cue)"')):
        if f.exists():
            m = re.search(pat, f.read_text(encoding="utf-8"), re.M)
            if m:
                return m.group(1)
    sys.exit("no encontré la ruta del disco (settings.toml / game.toml)")


# Palabra del pad (activa en bajo) con un solo botón apretado.
PAD = {"select": 0xFFFE, "start": 0xFFF7, "up": 0xFFEF, "right": 0xFFDF, "down": 0xFFBF,
       "left": 0xFF7F, "l2": 0xFEFF, "r2": 0xFDFF, "l1": 0xFBFF, "r1": 0xF7FF,
       "triangle": 0xEFFF, "circle": 0xDFFF, "cross": 0xBFFF, "square": 0x7FFF}


def frame():
    try:
        return call({"cmd": "get_registers"}, timeout=5).get("frame") or 0
    except OSError:
        return -1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("--frames", required=True, help="frames a capturar, separados por coma")
    ap.add_argument("--press", default="",
                    help="pulsaciones frame:botón separadas por coma (p. ej. 1500:start)")
    ap.add_argument("--pick", action="store_true",
                    help="guardar la última captura como launcher/art/<game>.png")
    a = ap.parse_args()

    game_dir = ROOT / "games" / a.game
    build = game_dir / "build-debugtools"
    exe = build / ((build / "psxrecomp_exe_name-psx-runtime.txt").read_text().split()[0] + ".exe")
    out_dir = ROOT / "launcher" / "art"
    cand = out_dir / "candidates"
    cand.mkdir(parents=True, exist_ok=True)
    frames = sorted(int(x) for x in a.frames.split(","))

    proc = subprocess.Popen([str(exe), "--no-launcher", "--disc", disc_for(game_dir, build)],
                            cwd=build, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shots = []
    try:
        t0 = time.time()
        if a.press:   # programarlas en el juego apenas responda el servidor
            while frame() < 1:
                if proc.poll() is not None or time.time() - t0 > 120:
                    sys.exit("el servidor de depuración no respondió")
                time.sleep(0.25)
            for item in a.press.split(","):
                f, b = item.split(":")
                buttons = PAD.get(b.strip().lower()) or int(b, 0)
                call({"cmd": "press", "buttons": buttons, "frames": 6, "at_frame": int(f)})
        for target in frames:
            while frame() < target:
                if proc.poll() is not None:
                    sys.exit(f"el juego se cerró (código {proc.returncode})")
                if time.time() - t0 > 900:
                    sys.exit("timeout")
                time.sleep(0.25)
            path = cand / f"{a.game}_{target}.png"
            # En juego, `screenshot` ya devuelve la superficie supersampleada (p. ej.
            # 2048x960); en menús/FMV devuelve la nativa y screenshot_hires puede servir.
            # Con OpenGL screenshot_hires cae a la nativa: quedarse con la más grande.
            p = str(path).replace("\\", "/")
            r = call({"cmd": "screenshot", "path": p})
            if (r.get("width") or 0) < 1000:
                r2 = call({"cmd": "screenshot_hires", "path": p + ".hi.png"})
                if r2.get("ok") and (r2.get("width") or 0) > (r.get("width") or 0):
                    os.replace(p + ".hi.png", p)
                    r = r2
                elif os.path.exists(p + ".hi.png"):
                    os.remove(p + ".hi.png")
            print(target, r.get("width"), r.get("height"), path)
            shots.append(path)
    finally:
        proc.kill()
    if a.pick and shots:
        pick(shots[-1], out_dir / f"{a.game}.png")


def pick(src: Path, dst: Path):
    """Copia la captura recortando las bandas negras (letterbox de los FMV)."""
    try:
        from PIL import Image
    except ImportError:
        shutil.copyfile(src, dst)
        print("arte (sin recortar, falta Pillow) ->", dst)
        return
    im = Image.open(src).convert("RGB")
    mask = im.convert("L").point(lambda v: 255 if v > 24 else 0)
    box = mask.getbbox()
    if box and (box[2] - box[0]) * (box[3] - box[1]) > im.width * im.height // 4:
        im = im.crop(box)
    from PIL import ImageOps, ImageStat
    if sum(ImageStat.Stat(im).mean) / 3 < 60:   # escenas oscuras: realzar un poco
        im = ImageOps.autocontrast(im, cutoff=1)
    im.save(dst)
    print("arte", im.size, "->", dst)


if __name__ == "__main__":
    main()
