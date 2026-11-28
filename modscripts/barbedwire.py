"""barbedwire.py OUT - (Wunsch 26.11.) "Kreiere Stacheldraht zum Ziehen."
 Ziehbare Mauer "A0BarbedWire" (Typ WALL wie Sandsack- und Hesco-Mauer: Modelle gerade/Kreuz/T/L wire_h/x/t/l.pie, die Engine waehlt
 je nach Nachbarn): Stacheldraht-Rolle (Concertina, Schraubenlinie) auf Y-Pfosten aus Stahl, je Arm drei Pfosten. Die Rolle ist niedrig
 (sie versperrt den Weg, aber nicht die Sicht und den Schuss) und schwach (schnell zerschossen), dafuer billig und schnell gezogen.
 Draehte als Kreuz aus zwei schmalen Baendern (von allen Seiten sichtbar), dazu kleine Stacheln.
 Neue Texturseite page-1422-wire.png. Ab Spielbeginn baubar (R-Sys-Spade1Mk1). NACH hesco.py.   barbedwire.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs"); ST = os.path.join(OUT, "stats")
PAGE = "page-1422-wire.png"

# ------------------------------------------------------------------ Textur 128 x 128: oben Draht (verzinkt, leicht rostig), unten Pfosten
N = 128
rng = np.random.RandomState(11)
a = np.zeros((N, N, 3), float)
wire = np.array([150, 152, 148], float)
rust = np.array([120, 78, 52], float)
for y in range(64):
    t = 0.5 + 0.5 * math.cos(y / 63.0 * math.pi * 2)          # Glanzstreifen quer zum Draht
    a[y, :] = wire * (0.75 + 0.35 * t)
mask = rng.rand(64, N) < 0.18
a[:64][mask] = a[:64][mask] * 0.5 + rust * 0.5
post = np.array([64, 66, 62], float)
a[64:, :] = post * (0.85 + 0.25 * rng.rand(64, N, 1))
a[64:, :, 0] += 18 * (rng.rand(64, N) < 0.25)                     # Rostflecken am Pfosten
img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5))
img.save(os.path.join(TP, PAGE))
UV_WIRE = (0.02, 0.02, 0.98, 0.48)
UV_POST = (0.02, 0.52, 0.98, 0.98)


class Model:
    def __init__(self):
        self.pts = []; self.pol = []

    def p(self, v):
        self.pts.append(tuple(float(c) for c in v)); return len(self.pts) - 1

    def quad2(self, A, B, C, D, uv):
        """beidseitig (Vorder- und Rueckseite)"""
        u0, v0, u1, v1 = uv
        ids = [self.p(A), self.p(B), self.p(C), self.p(D)]
        tx = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        for (i, j, k) in ((0, 1, 2), (0, 2, 3)):
            self.pol.append(((ids[i], ids[j], ids[k]), (tx[i], tx[j], tx[k])))
            self.pol.append(((ids[i], ids[k], ids[j]), (tx[i], tx[k], tx[j])))

    def ribbon(self, P, Q, w, uv, facing=None):
        """Draht von P nach Q als Band der Breite w (beidseitig); facing = Blickrichtung, zu der das Band flach liegt
        (bei der Rolle: von der Achse nach aussen); ohne facing ein Kreuz aus zwei Baendern"""
        P = np.array(P, float); Q = np.array(Q, float)
        d = Q - P; L = np.linalg.norm(d)
        if L < 1e-6: return
        d /= L
        if facing is not None:
            s1 = np.cross(d, np.array(facing, float))
            if np.linalg.norm(s1) > 1e-6:
                s1 /= np.linalg.norm(s1); h = s1 * w / 2
                self.quad2(P - h, Q - h, Q + h, P + h, uv)
                return
        up = np.array([0, 1, 0.0]) if abs(d[1]) < 0.9 else np.array([1, 0, 0.0])
        s1 = np.cross(d, up); s1 /= np.linalg.norm(s1)
        s2 = np.cross(d, s1)
        for s in (s1, s2):
            h = s * w / 2
            self.quad2(P - h, Q - h, Q + h, P + h, uv)

    def box(self, x0, x1, y0, y1, z0, z1, uv):
        c = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        for f in ((0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7), (1, 5, 6, 2), (3, 2, 6, 7)):
            self.quad2(*(c[i] for i in f), uv)

    def text(self):
        L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        L += ["\t%.2f %.2f %.2f" % p for p in self.pts]
        L += ["POLYGONS %d" % len(self.pol)]
        for ids, uvs in self.pol:
            L.append("\t200 3 %d %d %d %s" % (ids[0], ids[1], ids[2], " ".join("%.4f %.4f" % uv for uv in uvs)))
        return "\n".join(L) + "\n"


HALF = 64.0          # halbes Feld
RAD = 8.5            # Halbmesser der Rolle
CY = 9.0             # Achshoehe
PITCH = 5.5          # Abstand der Windungen
SEG = 7              # Stuecke je Windung
W = 0.9              # Drahtbreite


def coil(m, a0, a1, axis, phase):
    """Rolle entlang der Achse 'x' oder 'z' von a0 bis a1"""
    turns = (a1 - a0) / PITCH
    n = max(2, int(turns * SEG))
    prev = None
    for k in range(n + 1):
        t = k / n
        s = a0 + (a1 - a0) * t
        ang = phase + 2 * math.pi * turns * t
        r = RAD * (0.92 + 0.08 * math.sin(ang * 3.1))           # Rolle nicht ganz rund (gedrueckt)
        u, v = r * math.cos(ang), CY + r * math.sin(ang) * 0.9
        P = (s, v, u) if axis == "x" else (u, v, s)
        q = np.array(P); c = np.array((s, CY, 0.0) if axis == "x" else (0.0, CY, s))
        out = (q - c); out /= max(1e-6, np.linalg.norm(out))
        if prev is not None:
            m.ribbon(prev, P, W, UV_WIRE, facing=out)
            if k % 6 == 0:                                       # Stachel
                m.ribbon(tuple(q), tuple(q + out * 1.8), W * 0.7, UV_WIRE, facing=(0, 1, 0) if axis == "x" else (1, 0, 0))
        prev = P


def postY(m, x, z):
    """Y-Pfosten (Stahl): Pfahl + zwei schraege Arme"""
    m.box(x - 0.8, x + 0.8, 0.0, CY + RAD - 1.0, z - 0.8, z + 0.8, UV_POST)
    m.ribbon((x, CY + RAD - 2.0, z), (x - 3.0, CY + RAD + 2.5, z), 1.2, UV_POST)
    m.ribbon((x, CY + RAD - 2.0, z), (x + 3.0, CY + RAD + 2.5, z), 1.2, UV_POST)


def build(arms, seed):
    m = Model()
    rng = np.random.RandomState(seed)
    for arm in arms:
        ph = rng.rand() * 6.28
        if arm == "+x": coil(m, 0.0, HALF, "x", ph)
        if arm == "-x": coil(m, -HALF, 0.0, "x", ph)
        if arm == "+z": coil(m, 0.0, HALF, "z", ph)
        if arm == "-z": coil(m, -HALF, 0.0, "z", ph)
        for f in (0.33, 0.83):
            d = HALF * f
            if arm == "+x": postY(m, d, 0.0)
            if arm == "-x": postY(m, -d, 0.0)
            if arm == "+z": postY(m, 0.0, d)
            if arm == "-z": postY(m, 0.0, -d)
    postY(m, 0.0, 0.0)
    return m


MODELS = {"wire_h.pie": ("-x", "+x"), "wire_x.pie": ("-x", "+x", "+z", "-z"), "wire_t.pie": ("-x", "+x", "+z"), "wire_l.pie": ("-x", "+z")}
tri = 0
for k, (name, arms) in enumerate(MODELS.items()):
    m = build(arms, 71 + k)
    tri = max(tri, len(m.pol))
    open(os.path.join(SD, name), "w", encoding="latin-1", newline="").write(m.text())

sp = os.path.join(ST, "structure.json"); st = json.load(open(sp, encoding="utf-8"))
e = dict(st.get("A0BaBaSandbagWall") or st["A0BaBaHorizontalWall"])
e.update({"id": "A0BarbedWire", "name": "Barbed Wire", "structureModel": list(MODELS),
          "hitpoints": 90, "armour": 4, "thermal": 4, "buildPower": 6, "buildPoints": 12, "strength": "SOFT", "height": 0})
st["A0BarbedWire"] = e
json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); rs = json.load(open(rp, encoding="utf-8"))
res = rs["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0BarbedWire" not in res: res.append("A0BarbedWire")
json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Stacheldraht: A0BarbedWire (ziehbare Mauer, 4 Modelle, hoechstens %d Dreiecke), Seite %s" % (tri, PAGE))
