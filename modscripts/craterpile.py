"""craterpile.py OUT - Wunsch 17.11. 14:14: "Beim Krater sieht man einen kegelfoermigen Erdhaufen. Den schuettet der Bagger dann hinein."
Modell effects/craterpile.pie: unregelmaessiger Erdkegel (Radius 34, Hoehe 22) aus lockerem Aushub (Textur page-431-trench.png, Bereich
EARTH von trenchtex.py). Die Engine (modterrain::craterPiles) stellt ihn an den Rand jedes Kraters bzw. Schuetzenlochs und skaliert ihn
mit der Resttiefe - schaufelt ein Bagger den Krater zu, wird der Haufen kleiner und verschwindet.  Laeuft NACH trench.py.  craterpile.py OUT"""
import sys, os, math
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trenchtex as TX

OUT = sys.argv[1]
PAGE = "page-431-trench.png"
SIZE = float(TX.SZ)
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)

rng = np.random.RandomState(1714)
SEG = 18
RINGS = [(0.0, 22.0), (9.0, 18.5), (18.0, 12.0), (27.0, 5.0), (34.0, -1.5)]   # (Radius, Hoehe)
pts = []
uv = []


def add(x, y, z):
    pts.append((x, y, z))
    uv.append(((TX.EARTH_AT[0] + 64.0 + x * 0.9) / SIZE, (TX.EARTH_AT[1] + 64.0 + z * 0.9) / SIZE))
    return len(pts) - 1


apex = add(0.0, RINGS[0][1], 0.0)
ring_ids = []
wob = 0.85 + 0.3 * rng.rand(SEG)                         # Umriss unregelmaessig (Schaufelwuerfe)
for (r, h) in RINGS[1:]:
    ids = []
    for k in range(SEG):
        a = 2 * math.pi * k / SEG
        rr = r * (wob[k] if r > 0 else 1.0) * (1.0 + 0.06 * (rng.rand() - 0.5))
        hh = h + (2.0 * (rng.rand() - 0.5) if h > 0 else 0.0)
        ids.append(add(rr * math.cos(a), hh, rr * math.sin(a)))
    ring_ids.append(ids)

pol = []


def tri(a, b, c):
    # Aussenseite nach oben/aussen (Normale weg von der Kegelachse unten)
    A, B, C = (np.array(pts[i]) for i in (a, b, c))
    n = np.cross(B - A, C - A)
    centre = np.array([0.0, -40.0, 0.0])
    if n @ ((A + B + C) / 3.0 - centre) < 0: b, c = c, b
    pol.append((a, b, c))


for k in range(SEG):
    tri(apex, ring_ids[0][k], ring_ids[0][(k + 1) % SEG])
for i in range(len(ring_ids) - 1):
    r0, r1 = ring_ids[i], ring_ids[i + 1]
    for k in range(SEG):
        k2 = (k + 1) % SEG
        tri(r0[k], r1[k], r1[k2])
        tri(r0[k], r1[k2], r0[k2])

out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
out += ["\t%.3f %.3f %.3f" % p for p in pts]
out.append("POLYGONS %d" % len(pol))
for a, b, c in pol:
    out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
out.append("")
open(os.path.join(OUT, "effects", "craterpile.pie"), "w", newline="\n").write("\n".join(out))
print("Krater-Erdhaufen: effects/craterpile.pie (%d Punkte, %d Dreiecke)" % (len(pts), len(pol)))
