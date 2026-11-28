"""searchlight.py OUT - (Wunsch 26.11.) "Scheinwerferturm, der sich wie ein Sensor dreht."
 - Turm: der Scav-Ausguck (blbrlook.pie, Holz-/Stahlgeruest mit Huette) als eigenes Modell modsearchtower.pie mit einem Anschluss oben
   auf dem Huettendach.
 - Scheinwerfer: neues Modell modsearchlamp.pie (Trommel mit Glasscheibe auf einem Buegel, Scheibe nach vorn = -z) als Sensor-Turm
   ("SearchlightSensor", Reichweite 12 Felder). Gebaeude ohne Waffe drehen ihren Sensor von selbst (structure.cpp, turretSpinMs) -
   hier eine langsame Runde in 14 s.
 - Nachts zeichnet die Engine (modheadlights) aus der Scheibe einen langen weissen Lichtkegel und wirft echtes Licht auf den Boden,
   in Drehrichtung des Scheinwerfers.
 - Bauwerk A0BaBaSearchlight (Verteidigung mit Sensor, wie der Ausguck), ab Spielbeginn baubar (R-Sys-Spade1Mk1).
 Neue Texturseite page-1421-searchlight.png. NACH lookout.py.   searchlight.py OUT"""
import sys, os, json, math, shutil
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
SD = os.path.join(OUT, "structs"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
CD = os.path.join(OUT, "components", "weapons")   # (27.11.) das Spiel sucht Sensor-Modelle wie im Original unter weapons/ - ein Ordner sensors/ wird nie durchsucht
os.makedirs(CD, exist_ok=True)
PAGE = "page-1421-searchlight.png"

# ------------------------------------------------------------------ Textur (128 x 128): links Stahl, rechts oben Glas, rechts unten Rand
N = 128
img = Image.new("RGB", (N, N), (70, 72, 74))
d = ImageDraw.Draw(img)
rng = np.random.RandomState(7)
a = np.asarray(img).astype(float)
a[:, :64] += rng.normal(0, 6, (N, 64, 1))                      # Stahl, leicht fleckig
a[:, :64] *= np.linspace(1.08, 0.86, N)[:, None, None]
img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
d = ImageDraw.Draw(img)
# Glas: hell, warmweiss mit Reflektor-Ringen
for r in range(30, 0, -1):
    t = r / 30.0
    c = (int(255 - 25 * t), int(250 - 40 * t), int(225 - 70 * t))
    d.ellipse((96 - r, 32 - r, 96 + r, 32 + r), fill=c)
for r in (10, 18, 26):
    d.ellipse((96 - r, 32 - r, 96 + r, 32 + r), outline=(235, 225, 190))
# Rand der Trommel: dunkles Rot (Scav-Lack, verblasst)
d.rectangle((64, 64, 127, 127), fill=(96, 40, 30))
img = img.filter(ImageFilter.GaussianBlur(0.4))
img.save(os.path.join(TP, PAGE))
UV_STEEL = (0.02, 0.02, 0.48, 0.98)
UV_GLASS = (0.52, 0.02, 0.98, 0.48)
UV_RIM = (0.52, 0.52, 0.98, 0.98)


class Model:
    def __init__(self):
        self.pts = []; self.pol = []

    def p(self, v):
        self.pts.append(tuple(float(c) for c in v)); return len(self.pts) - 1

    def tri(self, A, B, C, uvs, out):
        ids = [self.p(A), self.p(B), self.p(C)]
        P0, P1, P2 = (np.array(self.pts[i]) for i in ids)
        if np.dot(np.cross(P1 - P0, P2 - P0), out) < 0:
            ids = [ids[0], ids[2], ids[1]]; uvs = [uvs[0], uvs[2], uvs[1]]
        self.pol.append((ids, uvs))

    def quad(self, A, B, C, D, uv, out):
        u0, v0, u1, v1 = uv
        self.tri(A, B, C, [(u0, v1), (u1, v1), (u1, v0)], out)
        self.tri(A, C, D, [(u0, v1), (u1, v0), (u0, v0)], out)

    def box(self, x0, x1, y0, y1, z0, z1, uv):
        c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
        P = lambda x, y, z: (x, y, z)
        faces = [
            (P(x0, y0, z0), P(x1, y0, z0), P(x1, y1, z0), P(x0, y1, z0)),
            (P(x1, y0, z1), P(x0, y0, z1), P(x0, y1, z1), P(x1, y1, z1)),
            (P(x0, y0, z1), P(x0, y0, z0), P(x0, y1, z0), P(x0, y1, z1)),
            (P(x1, y0, z0), P(x1, y0, z1), P(x1, y1, z1), P(x1, y1, z0)),
            (P(x0, y1, z0), P(x1, y1, z0), P(x1, y1, z1), P(x0, y1, z1)),
        ]
        for f in faces:
            out = np.mean(np.array(f), 0) - c
            self.quad(*f, uv, out)

    def text(self, connectors=None):
        L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        L += ["\t%.2f %.2f %.2f" % p for p in self.pts]
        L += ["POLYGONS %d" % len(self.pol)]
        for ids, uvs in self.pol:
            L.append("\t200 3 %d %d %d %s" % (ids[0], ids[1], ids[2], " ".join("%.4f %.4f" % uv for uv in uvs)))
        if connectors:
            L += ["CONNECTORS %d" % len(connectors)] + ["\t%d %d %d" % c for c in connectors]
        return "\n".join(L) + "\n"


# ------------------------------------------------------------------ Scheinwerfer (Sensor-Turm): Buegel + Trommel, Scheibe nach -z
m = Model()
R, LEN, CY = 6.5, 12.0, 10.0                     # Trommel-Halbmesser, Laenge, Achshoehe
m.box(-1.2, 1.2, 0.0, 4.0, -1.2, 1.2, UV_STEEL)                 # Sockel
m.box(-8.6, -7.4, 3.0, CY + 1.0, -1.0, 1.0, UV_STEEL)          # Buegel links
m.box(7.4, 8.6, 3.0, CY + 1.0, -1.0, 1.0, UV_STEEL)            # Buegel rechts
m.box(-8.6, 8.6, 3.0, 4.2, -1.0, 1.0, UV_STEEL)                # Buegel unten
K = 12
ring = [(R * math.cos(2 * math.pi * k / K), CY + R * math.sin(2 * math.pi * k / K)) for k in range(K)]
zf, zb = -LEN / 2, LEN / 2
for k in range(K):
    (x0, y0), (x1, y1) = ring[k], ring[(k + 1) % K]
    out = (math.cos(2 * math.pi * (k + 0.5) / K), math.sin(2 * math.pi * (k + 0.5) / K), 0)
    m.quad((x0, y0, zb), (x1, y1, zb), (x1, y1, zf), (x0, y0, zf), UV_RIM, out)
gu0, gv0, gu1, gv1 = UV_GLASS
gc = ((gu0 + gu1) / 2, (gv0 + gv1) / 2)
guv = lambda x, y: (gc[0] + (gu1 - gu0) / 2 * x / R, gc[1] + (gv1 - gv0) / 2 * (CY - y) / R)
for k in range(K):
    (x0, y0), (x1, y1) = ring[k], ring[(k + 1) % K]
    m.tri((0, CY, zf - 0.3), (x0, y0, zf), (x1, y1, zf), [guv(0, CY), guv(x0, y0), guv(x1, y1)], (0, 0, -1))   # Glas vorn
    m.tri((0, CY, zb + 0.8), (x1, y1, zb), (x0, y0, zb), [(0.75, 0.75)] * 3, (0, 0, 1))                         # Deckel hinten
open(os.path.join(CD, "modsearchlamp.pie"), "w", encoding="latin-1", newline="").write(m.text())

# ------------------------------------------------------------------ Turm: Scav-Ausguck mit Anschluss oben
src = None
for d0 in (SD, "/tmp/claude-0/cmp/base/structs"):
    for f in os.listdir(d0):
        if f.lower() == "blbrlook.pie":
            src = os.path.join(d0, f)
    if src: break
L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
i = next(k for k, l in enumerate(L) if l.startswith("POINTS"))
n = int(L[i].split()[1])
top = max(float(L[i + 1 + q].split()[1]) for q in range(n))
out, skip = [], 0
for l in L:
    if skip: skip -= 1; continue
    if l.startswith("CONNECTORS"): skip = int(l.split()[1]); continue
    out.append(l)
while out and not out[-1].strip(): out.pop()
out += ["CONNECTORS 1", "\t0 0 %d" % int(round(top)), ""]
open(os.path.join(SD, "modsearchtower.pie"), "w", encoding="latin-1", newline="").write("\n".join(out))

# ------------------------------------------------------------------ Werte
sp = os.path.join(ST, "sensor.json"); S = json.load(open(sp, encoding="utf-8"))
s = dict(S.get("SensorTower1Mk1") or S["BaBaLookoutSensor"])
s.update({"id": "SearchlightSensor", "name": "Searchlight", "location": "TURRET", "sensorModel": "modsearchlamp.pie", "range": 1536,
          "designable": 0})
s.pop("mountModel", None)
S["SearchlightSensor"] = s
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
tp = os.path.join(ST, "structure.json"); T = json.load(open(tp, encoding="utf-8"))
base = T.get("A0BaBaLookout") or T["Sys-SensoTower01"]
e = dict(base)
e.update({"id": "A0BaBaSearchlight", "name": "Searchlight Tower", "structureModel": ["modsearchtower.pie"], "sensorID": "SearchlightSensor",
          "turretSpinMs": 14000, "buildPower": 80, "buildPoints": 250, "hitpoints": 300, "type": "DEFENSE"})
e.pop("weapons", None)
T["A0BaBaSearchlight"] = e
json.dump(T, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); R_ = json.load(open(rp, encoding="utf-8"))
res = R_["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0BaBaSearchlight" not in res: res.append("A0BaBaSearchlight")
json.dump(R_, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Scheinwerferturm: A0BaBaSearchlight (Turm modsearchtower.pie, Anschluss bei %d), Scheinwerfer modsearchlamp.pie (%d Flaechen), Drehung 14 s" % (top, len(m.pol)))
