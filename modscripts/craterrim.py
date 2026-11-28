"""craterrim.py OUT - (Wunsch 22.11. 23:41 "in jeden Krater ... plus die Erdhaufen und den kleinen Erdrand, dann sieht es endlich wie ein
richtiger Krater aus"): effects/modcraterrim.pie - niedriger, unregelmaessiger Erdwall rund um den Krater (innen Radius ~48, Kamm bei ~58,
aussen ~74, Hoehe ~6), lockerer Aushub wie der Erdkegel (page-431-trench.png, Bereich EARTH von trenchtex.py). Die Engine (display3d,
Kraterflecken) legt ihn um jeden Krater, dazu Truemmer (Vanilla Wreck0-5) auf den Boden und zwei kleine Erdhaufen.
NACH craterpile.py.   craterrim.py OUT"""
import sys, os, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trenchtex as TX

OUT = sys.argv[1]
PAGE = "page-431-trench.png"
SIZE = float(TX.SZ)
rng = np.random.RandomState(2341)
SEG = 28
PROFILE = [(40.0, -1.5), (46.0, -1.0), (52.0, 3.5), (58.0, 6.0), (65.0, 3.0), (74.0, -1.0)]   # (Radius, Hoehe) innen -> aussen (23.11.: Fuss etwas weiter innen auf der Flanke)
FUNNEL = 26.0   # Engine: CRATER_DEPTH (Trichtertiefe in der Kratermitte)
pts, uv = [], []


def add(x, y, z):
    pts.append((x, y, z))
    uv.append(((TX.EARTH_AT[0] + 64.0 + x * 0.8) / SIZE, (TX.EARTH_AT[1] + 64.0 + z * 0.8) / SIZE))
    return len(pts) - 1


wob = 0.9 + 0.2 * rng.rand(SEG)
hw = 0.75 + 0.5 * rng.rand(SEG)
rings = []
for (r, h) in PROFILE:
    ids = []
    for k in range(SEG):
        a = 2 * math.pi * k / SEG
        rr = r * wob[k] * (1.0 + 0.04 * (rng.rand() - 0.5))
        hh = h * hw[k] if h > 0 else h
        # (Wunsch 23.11. 04:23 "Man kann oft unter die Krater schauen"): innerhalb des 128er-Feldes folgt der Wall der Trichterflanke
        # des Gelaendes (Mitte 26 tief, zu den Feldkanten hin flach - wie der Kraterfleck); vorher stand der innere Fuss waagerecht
        # ueber der Mulde. Die Engine skaliert die Hoehe mit der Trichtertiefe und dreht nur in 90-Grad-Schritten.
        edge = 64.0 / max(abs(math.cos(a)), abs(math.sin(a)))
        hh -= FUNNEL * max(0.0, 1.0 - rr / edge)
        ids.append(add(rr * math.cos(a), hh, rr * math.sin(a)))
    rings.append(ids)
pol = []
for i in range(len(rings) - 1):
    r0, r1 = rings[i], rings[i + 1]
    for k in range(SEG):
        k2 = (k + 1) % SEG
        for (a, b, c) in ((r0[k], r1[k], r1[k2]), (r0[k], r1[k2], r0[k2])):
            A, B, C = (np.array(pts[q]) for q in (a, b, c))
            if np.cross(B - A, C - A)[1] < 0: b, c = c, b           # Oberseite nach oben
            pol.append((a, b, c))
o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
o += ["\t%.3f %.3f %.3f" % p for p in pts]
o.append("POLYGONS %d" % len(pol))
for (a, b, c) in pol:
    o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
open(os.path.join(OUT, "effects", "modcraterrim.pie"), "w").write("\n".join(o) + "\n")
print("Krater-Erdwall: effects/modcraterrim.pie (%d Punkte, %d Dreiecke)" % (len(pts), len(pol)))
