"""nullturret.py OUT - (Wunsch 28.11. 02:00 "das Modell des Markers ... es sollte unten zu sein"): der Platzhalter-Turm der Waffenplaetze
(components/weapons/znullturret.pie - Hull Forge und Einheiten-Designer) war unten offen; von unten (z.B. kopfueber unter dem Rumpf
haengender Waffenplatz) sah man hinein und erkannte die Ausrichtung nicht. Jetzt: Boden aus 4 Dreiecken (Sechseck des unteren Randes),
Normale nach unten, gleiche Texturstelle wie der Rest. Laeuft einmal (erkennt den schon geschlossenen Boden)."""
import sys, os

OUT = sys.argv[1]
P = os.path.join(OUT, "components", "weapons", "znullturret.pie")
if not os.path.exists(P):
    print("znullturret.pie fehlt - uebersprungen"); sys.exit(0)
L = open(P, encoding="latin-1").read().split("\n")
pts, ip, inr, ipo = [], -1, -1, -1
for i, l in enumerate(L):
    t = l.split()
    if not t: continue
    if t[0] == "POINTS": ip = i
    if t[0] == "NORMALS": inr = i
    if t[0] == "POLYGONS": ipo = i
npts = int(L[ip].split()[1])
pts = [[float(x) for x in L[ip + 1 + k].split()[:3]] for k in range(npts)]
npo = int(L[ipo].split()[1])
polys = [L[ipo + 1 + k].split() for k in range(npo)]
# unterer Rand: Punkte mit y <= 1, im Kreis um die Mitte sortiert
import math
low = [k for k, p in enumerate(pts) if p[1] <= 1.01]
if len(low) < 3:
    print("znullturret.pie: kein unterer Rand gefunden - uebersprungen"); sys.exit(0)
cx = sum(pts[k][0] for k in low) / len(low); cz = sum(pts[k][2] for k in low) / len(low)
ring = sorted(low, key=lambda k: math.atan2(pts[k][2] - cz, pts[k][0] - cx))
# schon zu? (ein Dreieck nur aus Randpunkten)
if any(len(q) >= 5 and all(int(x) in low for x in q[2:5]) for q in polys):
    print("znullturret.pie: Boden schon geschlossen"); sys.exit(0)
uv = polys[0][5:11]   # Texturstelle wie das erste Dreieck
new = []
for j in range(1, len(ring) - 1):
    a, b, c = ring[0], ring[j], ring[j + 1]
    pa, pb, pc = pts[a], pts[b], pts[c]
    u = [pb[i] - pa[i] for i in range(3)]; v = [pc[i] - pa[i] for i in range(3)]
    ny = u[2] * v[0] - u[0] * v[2]   # y-Anteil von u x v
    if ny > 0: b, c = c, b           # Umlauf so, dass die Flaeche nach unten zeigt
    new.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join(uv)))
L[ipo] = "POLYGONS %d" % (npo + len(new))
L[ipo + npo + 1:ipo + npo + 1] = new
if inr >= 0:
    nn = int(L[inr].split()[1])
    L[inr] = "NORMALS %d" % (nn + len(new))
    L[inr + nn + 1:inr + nn + 1] = ["\t0 -1 0 0 -1 0 0 -1 0"] * len(new)
open(P, "w", encoding="latin-1", newline="\n").write("\n".join(L))
print("Platzhalter-Turm: Boden geschlossen (%d Dreiecke)" % len(new))
