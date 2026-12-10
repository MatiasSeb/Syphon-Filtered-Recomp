#!/usr/bin/env python3
"""Revisa que cada T("...") del launcher tenga traducción al inglés en launcher/src/i18n.cpp,
y que la tabla no tenga claves repetidas. Uso: python tools/check_i18n.py"""
import sys, pathlib

def groups(src):
    out=[];i=0;n=len(src)
    while i<n:
        c=src[i]
        if src.startswith('//',i): i=src.index('\n',i); continue
        if src.startswith('/*',i): i=src.index('*/',i)+2; continue
        if c=="'":
            j=i+1
            while src[j]!="'": j+= 2 if src[j]=='\\' else 1
            i=j+1; continue
        if c=='"':
            start=i; parts=[]
            while True:
                j=i+1
                while src[j]!='"': j+= 2 if src[j]=='\\' else 1
                parts.append(src[i+1:j]); i=j+1
                k=i
                while k<n and src[k] in ' \t\r\n': k+=1
                if k<n and src[k]=='"': i=k; continue
                break
            out.append((start,i,''.join(parts)))
            continue
        i+=1
    return out

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "launcher" / "src"


def table_keys():
    t = (SRC / "i18n.cpp").read_text(encoding="utf-8")
    a = t.index("kTable[] = {")
    b = t.index("\n};", a)
    g = groups(t[a:b])
    return [x[2] for x in g[0::2]], [x[2] for x in g[1::2]]


def main():
    es, en = table_keys()
    errors = []
    seen = set()
    for k in es:
        if k in seen:
            errors.append(f"i18n.cpp: clave repetida: {k!r}")
        seen.add(k)
    if len(es) != len(en):
        errors.append("i18n.cpp: la tabla no tiene pares es/en completos")
    for f in sorted(SRC.glob("*.cpp")):
        if f.name == "i18n.cpp":
            continue
        src = f.read_text(encoding="utf-8")
        for s, e, txt in groups(src):
            if src[max(0, s - 2):s] == "T(" and txt not in seen:
                errors.append(f"{f.name}:{src.count(chr(10), 0, s) + 1}: sin traducción: {txt!r}")
    for e in errors:
        print(e)
    print(f"check_i18n: {len(es)} textos, {len(errors)} problema(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
