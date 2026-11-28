"""Laser kraeftiger: Flug-/Strahl-Effekte der Laserwaffen breiter (x2,4) und mit zweiter, senkrechter Flaeche (von der Seite sichtbar, nicht mehr strichartig).
Betrifft FXPLAmmo / FXPLAmmo2 (Impuls-/Teilchenlaser), FXLFLSH (Cyborg-Laser).   laserglow.py OUT"""
import sys, os, re
OUT = sys.argv[1]
SRCS = {"fxplammo.pie": "/tmp/claude-0/cmp/base/effects/fxplammo.pie", "fxlflsh.pie": "/tmp/claude-0/cmp/base/effects/fxlflsh.pie",
        "fxplammo2.pie": os.path.join(OUT, "effects", "fxplammo2.pie")}
WF = 2.4
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
for name, src in SRCS.items():
    if not os.path.exists(src):
        src = "/tmp/claude-0/cmp/mp/effects/" + name
    t = open(src, encoding="latin-1", newline="").read()
    nl = "\r\n" if "\r\n" in t else "\n"
    L = t.replace("\r\n", "\n").split("\n")
    pi = next(i for i, l in enumerate(L) if l.strip().startswith("POINTS"))
    n = int(L[pi].split()[1])
    pts = [list(map(float, L[pi + 1 + k].split()[:3])) for k in range(n)]
    li = next(i for i, l in enumerate(L) if l.strip().startswith("POLYGONS"))
    m = int(L[li].split()[1]); pol = L[li + 1:li + 1 + m]
    if n != 4 or m != 2:
        print("uebersprungen (keine einfache Flaeche):", name, n, m); continue
    pts2 = [[x * WF, y, z] for x, y, z in pts]
    extra = [[0.0, x * WF, z] for x, y, z in pts]            # senkrechte Kreuz-Flaeche (x -> y)
    allp = pts2 + extra
    newpol = list(pol)
    for pl in pol:
        tok = pl.split(); a, b, c = int(tok[2]), int(tok[3]), int(tok[4])
        newpol.append("\t" + " ".join(tok[:2] + [str(a + 4), str(b + 4), str(c + 4)] + tok[5:]))
    out = L[:pi] + ["POINTS %d" % len(allp)] + ["\t%g %g %g" % tuple(p) for p in allp] + ["POLYGONS %d" % len(newpol)] + newpol + L[li + 1 + m:]
    open(os.path.join(OUT, "effects", name), "w", encoding="latin-1", newline="").write(nl.join(out))
    print("Laser-Effekt:", name)
