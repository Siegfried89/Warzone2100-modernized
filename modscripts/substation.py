"""substation.py OUT - Wunsch 17.11. 20:35: "Zusaetzlich ein Umspannwerk erschaffen. Das kann betrieben werden durch Strom von
1. Solarpaneelen, 2. Kraftwerksverbindung durch die Strommasten. Das Umspannwerk ist jetzt der zentrale Hub, ob Gebaeude PowerDown
oder nicht. Das ist das letzte Glied in der Kette."
 - Bauwerk "A0Substation" (Substation), 1 x 1 Feld wie die anderen Wirtschaftsbauten: Betonplatte mit Zaunpfosten, zwei Transformatoren
   mit Kuehlrippen und Porzellan-Durchfuehrungen, Portal-Geruest aus Stahl mit haengenden Isolatoren, kleines Schalthaus mit Warnschild;
   Streifen in Spielerfarbe. Modell structs/modsubstation.pie, Textur page-1325-substation.png (+ tcmask).
 - Engine (modgrid): ab dem ersten Umspannwerk laufen nur Gebaeude im Netz eines gespeisten Umspannwerks; reicht der Solarstrom, geht das
   Kraftwerk in Bereitschaft (kein Oelverbrauch, das Oel geht an die Tankstellen).
 - Baubar von Anfang an (wie Solarpaneel: Forschung R-Sys-Spade1Mk1)."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs")
os.makedirs(SD, exist_ok=True)
PAGE_NO = 1325
PAGE = "page-%d-substation.png" % PAGE_NO

# ---------------------------------------------------------------- Textur 256 x 256, Bereiche als (u0, u1, v0, v1)
# (Wunsch 20.11. 17:46 "Das Umspannwerk mit WZ Texturen versehen"): alle Flaechen aus Original-WZ-Texturen zusammengesetzt
# (page-11/12-player-buildings: Beton-Raster, Wellblech, Kuehlschlangen, Isolatoren, Stahlgitter, Gebaeudefront, Warnstreifen)
S = 256
WZTEX = "/home/claude/w/tex/texpages/"
p11 = Image.open(WZTEX + "page-11-player-buildings.png").convert("RGB")
p12 = Image.open(WZTEX + "page-12-player-buildings.png").convert("RGB")
img = Image.new("RGB", (S, S), (60, 60, 64))
tcm = np.zeros((S, S), np.uint8)
def put(x0, y0, x1, y1, src, box):
    img.paste(src.crop(box).resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))
    return (x0 / S + 0.002, x1 / S - 0.002, y0 / S + 0.002, y1 / S - 0.002)
U_CONC = put(0, 0, 128, 128, p11, (2, 2, 66, 66))                  # Betonplatte: WZ-Beton-Raster
U_TRAFO = put(128, 0, 256, 64, p11, (258, 222, 338, 302))          # Trafo-Kessel: WZ-Wellblech
U_FIN = put(128, 64, 256, 96, p11, (594, 104, 818, 196))           # Kuehlrippen: WZ-Kuehlschlangen
U_CER = put(0, 128, 64, 192, p12, (540, 10, 582, 100))             # Isolatoren: WZ-Isolator-Kanister
U_STEEL = put(64, 128, 128, 192, p11, (12, 300, 148, 436))         # Portal: WZ-Stahlgitter
U_HOUSE = put(128, 96, 256, 160, p11, (272, 44, 518, 176))         # Schalthaus: WZ-Gebaeudefront mit Tor
U_ROOF = put(128, 160, 256, 192, p11, (258, 400, 338, 440))        # Dach: dunkles WZ-Wellblech
U_SIGN = put(128, 192, 256, 256, p11, (164, 262, 246, 342))        # Warnstreifen (WZ)
team = Image.new("RGB", (128, 32), (205, 205, 205))                 # Spielerfarbe (Maske)
img.paste(team, (0, 192)); tcm[192:224, 0:128] = 220
U_TEAM = (0 / S + 0.002, 128 / S - 0.002, 192 / S + 0.002, 224 / S - 0.002)
U_DARK = put(0, 224, 128, 256, p11, (258, 320, 338, 340))          # Kabel / Sockel: dunkles Metall
img.save(os.path.join(TP, PAGE))
Image.fromarray(tcm, "L").convert("RGB").save(os.path.join(TP, "page-%d_tcmask.png" % PAGE_NO))

# ---------------------------------------------------------------- Geometrie (y = Hoehe, Feld = 128 x 128, Mitte = 0)
pts, polys = [], []
def P(p):
    pts.append(tuple(float(v) for v in p)); return len(pts) - 1
def face(vs, uvs, outward=None, twosided=False):
    a, b, c = (np.array(pts[i]) for i in vs[:3])
    n = np.cross(b - a, c - a)
    if outward is not None and np.dot(n, outward) < 0: vs = vs[::-1]; uvs = uvs[::-1]
    for v_, u_ in [(vs, uvs)] + ([(vs[::-1], uvs[::-1])] if twosided else []):
        for t in ((0, 1, 2), (0, 2, 3)) if len(v_) == 4 else ((0, 1, 2),):
            polys.append(([v_[k] for k in t], [u_[k] for k in t]))
def quv(r):
    u0, u1, v0, v1 = r
    return [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
def box(x0, y0, z0, x1, y1, z1, r_side, r_top=None, bottom=False):
    c = [P((x, y, z)) for y in (y0, y1) for z in (z0, z1) for x in (x0, x1)]
    # c index: y(0/1)*4 + z(0/1)*2 + x(0/1)
    ctr = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
    sides = [([0, 1, 5, 4], (0, 0, -1)), ([2, 3, 7, 6], (0, 0, 1)), ([0, 2, 6, 4], (-1, 0, 0)), ([1, 3, 7, 5], (1, 0, 0))]
    for idx, nrm in sides:
        q = [c[i] for i in idx]
        face(q, quv(r_side), outward=np.array(nrm, float))
    top = [c[4], c[5], c[7], c[6]]
    face(top, quv(r_top or r_side), outward=np.array((0, 1.0, 0)))
    if bottom: face([c[0], c[1], c[3], c[2]], quv(r_side), outward=np.array((0, -1.0, 0)))
def beam(p0, p1, w, r):
    p0, p1 = np.array(p0, float), np.array(p1, float)
    d = p1 - p0; d /= np.linalg.norm(d)
    up = np.array([0.0, 1.0, 0.0]) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
    side = np.cross(d, up); side /= np.linalg.norm(side); up = np.cross(side, d)
    cs = [P(e + side * sx * w / 2 + up * sy * w / 2) for e in (p0, p1) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    a, b = cs[:4], cs[4:]
    mid = (p0 + p1) / 2
    for k in range(4):
        q = [a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]]
        fc = sum(np.array(pts[i]) for i in q) / 4
        face(q, quv(r), outward=fc - mid)
def cyl(cx, y0, cz, r, h, reg, n=8):
    lo = [P((cx + r * math.cos(2 * math.pi * k / n), y0, cz + r * math.sin(2 * math.pi * k / n))) for k in range(n)]
    hi = [P((cx + r * math.cos(2 * math.pi * k / n), y0 + h, cz + r * math.sin(2 * math.pi * k / n))) for k in range(n)]
    u0, u1, v0, v1 = reg
    for k in range(n):
        q = [lo[k], lo[(k + 1) % n], hi[(k + 1) % n], hi[k]]
        uu0 = u0 + (u1 - u0) * k / n; uu1 = u0 + (u1 - u0) * (k + 1) / n
        face(q, [(uu0, v1), (uu1, v1), (uu1, v0), (uu0, v0)], outward=np.array((math.cos(2 * math.pi * (k + 0.5) / n), 0, math.sin(2 * math.pi * (k + 0.5) / n))))
    c = P((cx, y0 + h, cz))
    for k in range(n):
        face([c, hi[k], hi[(k + 1) % n]], [(u0, v0), (u1, v0), (u1, v1)], outward=np.array((0, 1.0, 0)))
def insulator(x, y, z, h=16, r=3.2):
    cyl(x, y, z, r * 0.55, h, U_CER, 6)
    for k in range(4):                                             # Schirme
        cyl(x, y + 2 + k * (h - 4) / 3.5, z, r, 1.6, U_CER, 8)

H0 = 3.0
box(-60, 0, -60, 60, H0, 60, U_CONC, U_CONC)                                       # Betonplatte
# zwei Transformatoren (links / rechts, mittig) mit Kuehlrippen, Durchfuehrungen oben
TZ0, TZ1 = -22.0, 12.0
for sx in (-1, 1):
    x0 = sx * 30
    box(x0 - 16, H0, TZ0, x0 + 16, H0 + 34, TZ1, U_TRAFO, U_TRAFO)
    for k in range(6):                                                             # Rippen links und rechts
        z = TZ0 + 3 + k * 5.4
        box(x0 - 21, H0 + 4, z, x0 - 16, H0 + 30, z + 2, U_FIN)
        box(x0 + 16, H0 + 4, z, x0 + 21, H0 + 30, z + 2, U_FIN)
    box(x0 - 16, H0 + 34, TZ0, x0 + 16, H0 + 36, TZ1, U_TEAM, U_TEAM)              # Deckel-Streifen Spielerfarbe
    for k in range(3):
        insulator(x0 - 10 + k * 10, H0 + 36, (TZ0 + TZ1) / 2, 18, 3.4)
# Portal-Geruest hinten: zwei Rahmen, Querbalken, haengende Isolatoren
GZ = (28.0, 54.0)
for z in GZ:
    for x in (-52.0, 52.0):
        beam((x, H0, z), (x, H0 + 76, z), 4.0, U_STEEL)
        beam((x, H0 + 10, z), (x * 0.8, H0 + 30, z), 2.0, U_STEEL)                  # Streben
    beam((-54, H0 + 74, z), (54, H0 + 74, z), 4.0, U_STEEL)
    beam((-54, H0 + 63, z), (54, H0 + 63, z), 2.5, U_STEEL)
    for k in range(3):
        insulator(-30 + k * 30, H0 + 50, z, 12, 2.6)
beam((-52, H0 + 74, GZ[0]), (-52, H0 + 74, GZ[1]), 3.0, U_STEEL)
beam((52, H0 + 74, GZ[0]), (52, H0 + 74, GZ[1]), 3.0, U_STEEL)
# Leitungen von den Trafos zum Portal
for sx in (-1, 1):
    for k in range(3):
        x = sx * 30 - 10 + k * 10
        beam((x, H0 + 54, (TZ0 + TZ1) / 2), (-30 + k * 30, H0 + 50, GZ[0]), 1.0, U_DARK)
# Schaltschraenke vorn rechts
for k in range(3):
    x = 22 + k * 12.5
    box(x, H0, -56, x + 11, H0 + 20, -46, U_STEEL, U_TEAM)
# Schalthaus vorn links mit Warnschild
box(-56, H0, -58, -26, H0 + 24, -36, U_HOUSE, U_ROOF)
box(-58, H0 + 24, -60, -24, H0 + 27, -34, U_ROOF, U_ROOF)
box(-44, H0 + 8, -58.6, -36, H0 + 16, -58.2, U_SIGN)
# Zaunpfosten mit zwei Draehten rundum
corners = [(-60, -60), (60, -60), (60, 60), (-60, 60)]
for i in range(4):
    (ax, az), (bx, bz) = corners[i], corners[(i + 1) % 4]
    for t in np.linspace(0, 1, 7)[:-1]:
        x, z = ax + (bx - ax) * t, az + (bz - az) * t
        beam((x, H0, z), (x, H0 + 16, z), 1.6, U_STEEL)
    for hgt in (H0 + 8, H0 + 15):
        beam((ax, hgt, az), (bx, hgt, bz), 0.7, U_DARK)

out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
out += ["\t%.3f %.3f %.3f" % p for p in pts]
out.append("POLYGONS %d" % len(polys))
for tri, uv in polys:
    out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
open(os.path.join(SD, "modsubstation.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")

# ---------------------------------------------------------------- Bauwerk + Forschung
sp = os.path.join(ST, "structure.json"); Sx = json.load(open(sp, encoding="utf-8"))
s = copy.deepcopy(Sx["A0PowerPole"])
s.update({"id": "A0Substation", "name": "Substation", "type": "GENERIC", "structureModel": ["modsubstation.pie"], "width": 1, "breadth": 1,
          "height": 3, "hitpoints": 700, "buildPoints": 450, "buildPower": 200, "armour": 8, "thermal": 6, "strength": "MEDIUM"})
for k in ("requiresPower", "incomeProvide", "storageProvide"):
    s.pop(k, None)
Sx["A0Substation"] = s
json.dump(Sx, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); R = json.load(open(rp, encoding="utf-8"))
rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0Substation" not in rs: rs.append("A0Substation")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Umspannwerk A0Substation: structs/modsubstation.pie (%d Punkte, %d Dreiecke), Forschung R-Sys-Spade1Mk1" % (len(pts), len(polys)))
