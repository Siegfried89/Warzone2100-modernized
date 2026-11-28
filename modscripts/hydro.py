"""hydro.py OUT - Wunsch 17.11. 21:13 ("viel spaeter ein Wasserkraftwerk fuer Wassermaps") + 22:42 ("alles, was sonst noch offen ist,
selbstaendig machen"): Wasserkraftwerk "A0HydroPlant" (1 x 1 Feld) - nur am Wasser baubar (mindestens 2 Wasserfelder rundherum, Engine prueft
beim Platzieren), liefert Tag und Nacht gleichmaessig Energie (+2 je Sekunde) und speist das Stromnetz als stetige Quelle (Leistung 60).
Modell: Betonmauer mit Ueberlauf, Turbinenhaus mit Fensterband, zwei Druckrohre, Schaltanlage; eigene Textur page-1345-hydro.png.
Forschung "Hydroelectric Power" nach dem Kraftwerksmodul; in der Kampagne freigegeben."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
SD = os.path.join(OUT, "structs"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
PAGE = "page-1345-hydro.png"
S = 256
rng = np.random.default_rng(1345)
tex = np.zeros((S, S, 3), np.float32)
def fill(x0, y0, x1, y1, col, noise=0.06):
    tex[y0:y1, x0:x1] = np.array(col, np.float32) * (1 - noise + noise * 2 * rng.random((y1 - y0, x1 - x0, 1)))
def R(x0, y0, x1, y1): return ((x0 + 1) / S, (x1 - 1) / S, (y0 + 1) / S, (y1 - 1) / S)
fill(0, 0, 128, 128, (150, 146, 138)); [tex.__setitem__((slice(y, y + 1), slice(0, 128)), tex[y:y + 1, 0:128] * 0.7) for y in range(0, 128, 32)]
R_CONC = R(0, 0, 128, 128)
fill(128, 0, 256, 128, (112, 118, 126)); [tex.__setitem__((slice(0, 128), slice(x, x + 1)), tex[0:128, x:x + 1] * 0.7) for x in range(128, 256, 32)]
R_STEEL = R(128, 0, 256, 128)
fill(0, 128, 128, 192, (60, 110, 160), 0.15)                  # Wasser (Ueberlauf) mit Schaumstreifen
for y in range(128, 192, 7): tex[y:y + 2, 0:128] = (215, 230, 240)
R_WATER = R(0, 128, 128, 192)
fill(128, 128, 256, 192, (70, 74, 80))                         # Turbinenhaus-Fassade mit Fensterband
tex[150:166, 132:252] = (120, 190, 230)
for x in range(132, 252, 12): tex[150:166, x:x + 2] = (50, 54, 60)
R_HOUSE = R(128, 128, 256, 192)
fill(0, 192, 256, 256, (40, 42, 46))                           # Rohre / dunkle Teile
R_DARK = R(0, 192, 256, 256)
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))

pts, tris = [], []
def P(p): pts.append(tuple(float(v) for v in p)); return len(pts) - 1
def quad(cs, r, outward):
    u0, u1, v0, v1 = r
    vs = [P(c) for c in cs]; uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
    a, b, c = (np.array(pts[i]) for i in vs[:3])
    if np.dot(np.cross(b - a, c - a), outward) < 0: vs = vs[::-1]; uv = uv[::-1]
    tris.extend([([vs[0], vs[1], vs[2]], [uv[0], uv[1], uv[2]]), ([vs[0], vs[2], vs[3]], [uv[0], uv[2], uv[3]])])
def box(x0, y0, z0, x1, y1, z1, r, top=None):
    c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
    for f in (((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)), ((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)),
              ((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)), ((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0))):
        quad([np.array(p, float) for p in f], r, sum(np.array(p, float) for p in f) / 4 - c)
    quad([np.array(p, float) for p in ((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1))], top or r, np.array((0, 1.0, 0)))
def hpipe(x, y0, z0, y1, z1, rad, r, n=8):
    p0, p1 = np.array((x, y0, z0), float), np.array((x, y1, z1), float); d = p1 - p0; d /= np.linalg.norm(d)
    s_ = np.array((1.0, 0, 0)); up = np.cross(d, s_)
    for k in range(n):
        a1, a2 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        o1 = s_ * math.cos(a1) * rad + up * math.sin(a1) * rad; o2 = s_ * math.cos(a2) * rad + up * math.sin(a2) * rad
        quad([p0 + o1, p0 + o2, p1 + o2, p1 + o1], r, (o1 + o2) / 2)
# Staumauer (hinten, z > 0) mit Ueberlauf, Turbinenhaus vorn, zwei Druckrohre schraeg von der Mauerkrone zum Haus
box(-58, 0, 22, 58, 46, 50, R_CONC)
quad([np.array(p, float) for p in ((-18, 4, 21.6), (18, 4, 21.6), (18, 42, 21.6), (-18, 42, 21.6))], R_WATER, np.array((0, 0, -1.0)))   # Ueberlauf
box(-46, 0, -44, 46, 30, 4, R_HOUSE, top=R_STEEL)
box(-40, 30, -38, 40, 34, -2, R_STEEL)
for x in (-30, 30): hpipe(x, 42, 22, 22, 2, 5, R_DARK)
box(-56, 0, -56, -42, 20, -42, R_STEEL); box(42, 0, -56, 56, 20, -42, R_STEEL)              # Schaltanlage / Trafos
for x in (-52, -46, 46, 52): box(x - 1, 20, -50, x + 1, 30, -48, R_DARK)                     # Isolatoren
out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)] + ["\t%.3f %.3f %.3f" % p for p in pts]
out.append("POLYGONS %d" % len(tris))
for tri, uv in tris: out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % u for u in uv)))
open(os.path.join(SD, "modhydro.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")

Sx = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
h = copy.deepcopy(Sx["A0PowerPole"])
h.update({"id": "A0HydroPlant", "name": "Hydroelectric Plant", "type": "GENERIC", "structureModel": ["modhydro.pie"], "width": 1, "breadth": 1,
          "height": 2, "hitpoints": 1600, "buildPoints": 1800, "buildPower": 350, "armour": 14, "thermal": 14, "strength": "BUNKER"})
for k in ("requiresPower", "incomeProvide", "storageProvide"): h.pop(k, None)
Sx["A0HydroPlant"] = h
json.dump(Sx, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
Rr = json.load(open(os.path.join(ST, "research.json"), encoding="utf-8"))
pre = [x for x in ("R-Struc-PowerModuleMk1", "R-Sys-Engineering01") if x in Rr][:1]
Rr["R-Struc-HydroPlant"] = {"iconID": "IMAGE_RES_POWERTECH", "id": "R-Struc-HydroPlant", "name": "Hydroelectric Power", "requiredResearch": pre,
                            "researchPoints": 2800, "researchPower": 250, "resultStructures": ["A0HydroPlant"], "statID": "A0HydroPlant"}
json.dump(Rr, open(os.path.join(ST, "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableResearch(\"R-Struc-HydroPlant\", P); } catch (e) {}   // Wasserkraftwerk (17.11.)\n", 1)
open(M, "w", encoding="utf-8").write(js)
print("Wasserkraftwerk: structs/modhydro.pie (%d Punkte), Bauwerk A0HydroPlant, Forschung R-Struc-HydroPlant nach %s" % (len(pts), pre))
