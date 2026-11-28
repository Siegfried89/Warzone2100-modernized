"""boomgate.py OUT - Wunsch 17.11. 14:14: "Bahnuebergangsschranken oder die Uebergangsschranken auch ab und zu auf den Strassen platzieren."
Zwei Deko-Objekte (Features) fuer die Stadtkarte:
  BoomGateOpen    Schranke offen: Antriebskasten, weiss-roter Pfosten, Schlagbaum rot-weiss gestreift fast senkrecht hochgeklappt,
                  Andreaskreuz (Bahnuebergang) und zwei rote Blinklichter
  BoomGateClosed  dieselbe Schranke geschlossen: Schlagbaum waagerecht ueber die Fahrbahn (gut 1 Feld lang)
Modell-Ursprung = Pfosten auf dem Randfeld; der Baum zeigt nach +x (die Karte dreht ihn quer zur Strasse).
Textur: page-472-boomgate.png (Farbfelder).   boomgate.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
PAGE = "page-472-boomgate.png"
TS = 128.0
os.makedirs(os.path.join(OUT, "features"), exist_ok=True)
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)

# ---- Textur: Farbfelder 32x32 (mit leichtem Rauschen, damit es nicht wie Plastik wirkt)
COL = {"white": (232, 230, 222), "red": (196, 28, 24), "grey": (150, 152, 150), "dark": (62, 64, 66), "black": (22, 22, 24),
       "lamp": (255, 70, 40), "yellow": (222, 182, 40), "steel": (118, 122, 126)}
SLOT = {k: (i % 4, i // 4) for i, k in enumerate(COL)}
img = np.zeros((128, 128, 3), np.float64)
rng = np.random.RandomState(472)
for k, (cx, cy) in SLOT.items():
    patch = np.array(COL[k], float)[None, None, :] * (0.94 + 0.10 * rng.rand(32, 32))[..., None]
    img[cy * 32:(cy + 1) * 32, cx * 32:(cx + 1) * 32] = patch
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))


def uvs(col):
    cx, cy = SLOT[col]
    u0, v0 = (cx * 32 + 4) / TS, (cy * 32 + 4) / TS
    u1, v1 = (cx * 32 + 28) / TS, (cy * 32 + 28) / TS
    return [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]


class Model:
    def __init__(self):
        self.pts = []; self.pol = []

    def quad(self, a, b, c, d, col, centre):
        ids = []
        for p in (a, b, c, d):
            self.pts.append(tuple(p)); ids.append(len(self.pts) - 1)
        uv = uvs(col)
        A, B, C = (np.array(self.pts[i]) for i in ids[:3])
        n = np.cross(B - A, C - A)
        order = (0, 1, 2, 3) if n @ ((A + B + C) / 3.0 - centre) >= 0 else (0, 3, 2, 1)
        i0, i1, i2, i3 = (ids[o] for o in order)
        u0, u1, u2, u3 = (uv[o] for o in order)
        self.pol.append((i0, i1, i2, u0, u1, u2))
        self.pol.append((i0, i2, i3, u0, u2, u3))

    def box(self, x0, x1, y0, y1, z0, z1, col, xf=None, bottom=False):
        c = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        if xf is not None: c = [xf(p) for p in c]
        P = lambda ix, iy, iz: c[ix * 4 + iy * 2 + iz]
        centre = np.mean(np.array(c), axis=0)
        cols = col if isinstance(col, dict) else {}
        def cc(face): return cols.get(face, col if not isinstance(col, dict) else "grey")
        self.quad(P(0, 0, 0), P(0, 0, 1), P(0, 1, 1), P(0, 1, 0), cc("-x"), centre)
        self.quad(P(1, 0, 0), P(1, 1, 0), P(1, 1, 1), P(1, 0, 1), cc("+x"), centre)
        self.quad(P(0, 1, 0), P(0, 1, 1), P(1, 1, 1), P(1, 1, 0), cc("+y"), centre)
        if bottom: self.quad(P(0, 0, 0), P(1, 0, 0), P(1, 0, 1), P(0, 0, 1), cc("-y"), centre)
        self.quad(P(0, 0, 0), P(1, 0, 0), P(1, 1, 0), P(0, 1, 0), cc("-z"), centre)
        self.quad(P(0, 0, 1), P(0, 1, 1), P(1, 1, 1), P(1, 0, 1), cc("+z"), centre)

    def text(self):
        out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.pol))
        for a, b, c, ua, ub, uc in self.pol:
            out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
        out.append("")
        return "\n".join(out)


PIVOT = (0.0, 36.0, 0.0)
ARM_L = 150.0


def gate(angle_deg):
    m = Model()
    # Antriebskasten (grau) mit dunklem Deckel, Pfosten weiss mit roten Ringen
    m.box(-9, 9, 0, 22, -8, 8, {"-x": "grey", "+x": "grey", "+y": "dark", "-z": "grey", "+z": "grey"})
    for k, (y0, y1) in enumerate(((22, 27), (27, 32), (32, 37))):
        m.box(-3, 3, y0, y1, -3, 3, "red" if k % 2 == 0 else "white")
    # Schlagbaum: um den Drehpunkt (z-Achse) gekippt; Gegengewicht hinter dem Drehpunkt
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    def rot(p):
        x, y, z = p[0], p[1] - PIVOT[1], p[2]
        return (x * ca - y * sa, PIVOT[1] + x * sa + y * ca, z)
    m.box(-22, -4, -5, 5, 4, 10, "dark", rot, bottom=True)                   # Gegengewicht
    seg = 15.0
    n = int(ARM_L // seg)
    for i in range(n):
        x0 = 4 + i * seg; x1 = min(4 + (i + 1) * seg, 4 + ARM_L)
        m.box(x0, x1, -2.5, 2.5, 5, 9, "red" if i % 2 == 0 else "white", rot, bottom=True)
    m.box(-4, 4, -4, 4, 3, 11, "steel", rot, bottom=True)                    # Lager
    # Andreaskreuz am eigenen Pfahl (vor der Schranke) + zwei rote Blinklichter
    sx, sz = -16.0, -14.0
    m.box(sx - 1.5, sx + 1.5, 0, 66, sz - 1.5, sz + 1.5, "steel")
    for sgn in (1, -1):
        L, W, T = 26.0, 3.6, 0.8
        def xf(p, sgn=sgn):
            ang = math.radians(35 * sgn)
            x, y = p[0], p[1]
            return (sx + x * math.cos(ang) - y * math.sin(ang), 60 + x * math.sin(ang) + y * math.cos(ang), sz - 2.2 + p[2])
        m.box(-L, L, -W, W, -T, T, {"-z": "white", "+z": "white", "-x": "red", "+x": "red", "+y": "red"}, xf, bottom=True)
        m.box(-L, L, -W - 1.0, -W, -T - 0.2, T + 0.2, "red", xf, bottom=True)
        m.box(-L, L, W, W + 1.0, -T - 0.2, T + 0.2, "red", xf, bottom=True)
    m.box(sx - 9, sx + 9, 43, 49, sz - 2.2, sz - 1.2, "black")                  # Lampentraeger
    for lx in (sx - 6, sx + 6):
        m.box(lx - 3, lx + 3, 43, 49, sz - 4.2, sz - 2.2, "lamp")
    return m


for name, ang in (("boomgate_o.pie", 82.0), ("boomgate_c.pie", 0.0)):
    open(os.path.join(OUT, "features", name), "w", newline="\n").write(gate(ang).text())

fp = os.path.join(OUT, "stats", "features.json")
F = json.load(open(fp, encoding="utf-8"))
for fid, nm, mdl in (("BoomGateOpen", "*Level Crossing Gate*", "boomgate_o.pie"), ("BoomGateClosed", "*Level Crossing Gate (closed)*", "boomgate_c.pie")):
    F[fid] = {"id": fid, "name": nm, "model": mdl, "type": "BUILDING", "width": 1, "breadth": 1, "hitpoints": 60, "armour": 4,
              "lineOfSight": 0, "startVisible": 0, "tileDraw": 1}
json.dump(F, open(fp, "w", encoding="utf-8"), indent=4, sort_keys=True)
print("Bahnschranken: BoomGateOpen / BoomGateClosed (page 472)")
