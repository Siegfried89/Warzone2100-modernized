"""legfix.py OUT  -- schwarzer 'Holster'-Streifen an den Hosenbeinen. NUR fuer die New-Paradigm-Variante des Sunpunk (exbloke3dn/runanim3dn/fireknee3dn und die
Bazooka-Version ...3dnb). Alle anderen Varianten (blaue Hosen usw.) bleiben unangetastet (Wunsch 13.11.: "Versaue die schoenen blauen Hosen nicht wieder").
Urspruenglicher Text: schwarzer 'Holster'-Streifen an den Hosenbeinen der 3D-Scavs.
Ursache: die Beinpolygone der Innenseite (Ebenen 4/5 rechtes, 8/9 linkes Bein) lesen die schwarze Naht der Hosentextur
(page-32, Spalten u = 0.47 bis 0.60). Beim Laufen/Schiessen sieht man diese Flaechen von aussen als schwarzen Streifen
mit schwarzem Block am Schienbein. Loesung: UV dieser Polygone in die blaue Hosenflaeche daneben verschieben
(rechtes Bein 0.09 nach links, linkes Bein 0.09 nach rechts). Wirkt in allen drei Posen (Ruhe, Laufen, Schiessen) und damit in allen Varianten,
weil variants/wild/newguys/... ihre Dateien aus diesen drei Basisdateien ableiten. Laeuft deshalb direkt nach backfix.py.
legfix.py OUT"""
import os, sys
import numpy as np
from PIL import Image
OUT = sys.argv[1]; B = os.path.join(OUT, "components", "bodies")
tex = np.array(Image.open(os.path.join(OUT, "texpages", "page-32-punk.png")).convert("RGBA")).astype(float)
SHIFT = 0.09
def samp(u, v): return tex[min(255, int(v * 256)), min(255, int(u * 256))]
tot = 0
for f in sorted(os.listdir(B)):
    if not (f.endswith(".pie") and ("exbloke3d" in f or "runanim3d" in f or "fireknee3d" in f)): continue
    if not (f.endswith("3dn.pie") or f.endswith("3dnb.pie")): continue     # nur New-Paradigm-Sunpunk
    p = os.path.join(B, f); L = open(p, encoding="latin-1").read().split("\n")
    lvl = 0; i = 0; n_fix = 0
    while i < len(L):
        w = L[i].split()
        if w and w[0] == "LEVEL": lvl = int(w[1])
        if w and w[0] == "POLYGONS" and lvl in (4, 5, 8, 9):
            m = int(w[1])
            for k in range(i + 1, i + 1 + m):
                t = L[k].split(); c = int(t[1]); uv = np.array(list(map(float, t[2 + c:2 + 3 * c]))).reshape(c, 2)
                cu, cv = uv.mean(0)
                dark = [q for q in [samp(cu, cv)] + [samp(a, b) for a, b in uv] if q[3] > 200 and q[:3].mean() < 45]   # Mitte oder Ecke auf der schwarzen Naht
                if dark and 0.46 <= cu <= 0.61:
                    uv[:, 0] += -SHIFT if cu < 0.545 else SHIFT
                    L[k] = "\t" + " ".join(t[:2 + c] + ["%g" % x for x in uv.reshape(-1)]); n_fix += 1
            i += m
        i += 1
    if n_fix:
        open(p, "w", encoding="latin-1", newline="").write("\n".join(L)); tot += n_fix
print("Hosenbein-Naht (Holster-Streifen) bereinigt: %d Polygone" % tot)
