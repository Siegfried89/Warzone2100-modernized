"""deco.py OUT - Wunsch 17.11. 21:53 ("anscheinend hatten die ja bereits schon viel Schlachtfelddekoration - wie das Wrack da und vieles mehr",
Bilder aus dem WZ-Intro) + 22:42 ("alles, was sonst noch offen ist, selbstaendig machen"): Schlachtfeld-Deko wie im Intro:
 - IntroDecoLamp: hohe Strassenlaterne (Mast, Ausleger, Leuchtkopf) wie die Laternen am Rand der Intro-Strasse
 - IntroDecoWreck: schraeg im Boden steckendes Panzerwrack (unser mittleres Wrack, 35 Grad nach vorn gekippt, halb eingegraben)
 - IntroDecoRubble: Truemmerhaufen aus Betonbrocken
Die Engine (modlava) verteilt sie in Gefechten (nicht in der Kampagne) in kleinen Gruppen: Laternenreihen an Strassen-/Freiflaechen, Wrack mit
Truemmern - abseits von Basen und Oelquellen. Texturen: Laterne/Truemmer von page-1331 (Intro-VTOL: Grau, Lampengelb), Wrack von seiner Seite."""
import sys, os, json, math
import numpy as np

OUT = sys.argv[1]
FT = os.path.join(OUT, "features"); ST = os.path.join(OUT, "stats")
os.makedirs(FT, exist_ok=True)
S = 512.0
def R(x0, y0, x1, y1): return ((x0 + 1.5) / S, (x1 - 1.5) / S, (y0 + 1.5) / S, (y1 - 1.5) / S)
R_GREY = R(192, 0, 384, 192); R_STRUT = R(192, 320, 512, 384); R_LAMP = R(128, 320, 192, 384); R_DARK = R(448, 192, 512, 320); R_BELLY = R(0, 192, 192, 320)

class Mesh:
    def __init__(self): self.pts, self.tris = [], []
    def P(self, p): self.pts.append(tuple(float(v) for v in p)); return len(self.pts) - 1
    def quad(self, cs, r, outward=None):
        u0, u1, v0, v1 = r
        vs = [self.P(c) for c in cs]; uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        a, b, c = (np.array(self.pts[i]) for i in vs[:3])
        if outward is not None and np.dot(np.cross(b - a, c - a), outward) < 0: vs = vs[::-1]; uv = uv[::-1]
        self.tris += [([vs[0], vs[1], vs[2]], [uv[0], uv[1], uv[2]]), ([vs[0], vs[2], vs[3]], [uv[0], uv[2], uv[3]])]
    def box(self, x0, y0, z0, x1, y1, z1, r, rot=None, off=(0, 0, 0)):
        def T(p):
            p = np.array(p, float)
            if rot is not None: p = rot @ p
            return p + np.array(off, float)
        c = (np.array([x0 + x1, y0 + y1, z0 + z1]) / 2)
        faces = [((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)), ((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)),
                 ((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)), ((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)),
                 ((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1))]
        for f in faces:
            pts = [T(p) for p in f]
            self.quad(pts, r, sum(pts) / 4 - T(c))
    def write(self, path, page):
        out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.tris))
        for tri, uv in self.tris: out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % u for u in uv)))
        open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")

def rotx(a): c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
def roty(a): c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])

# Strassenlaterne (Mod-Massstab: ~70 hoch)
m = Mesh()
m.box(-5, 0, -5, 5, 4, 5, R_STRUT)                        # Sockel
m.box(-1.6, 4, -1.6, 1.6, 66, 1.6, R_GREY)                # Mast
m.box(-1.2, 64, -1.2, 1.2, 66.5, 18, R_GREY)              # Ausleger
m.box(-3.5, 61, 14, 3.5, 65, 22, R_STRUT)                 # Leuchtkopf
m.box(-2.8, 60.4, 15, 2.8, 61, 21, R_LAMP)                # Leuchtflaeche
m.write(os.path.join(FT, "introdecolamp.pie"), "page-1331-introvtol.png")

# Truemmerhaufen aus Betonbrocken
rng = np.random.default_rng(71)
m = Mesh()
for k in range(11):
    a = rng.uniform(0, 2 * math.pi); r = rng.uniform(0, 22); sz = rng.uniform(4, 10)
    rot = roty(rng.uniform(0, math.pi)) @ rotx(rng.uniform(-0.5, 0.5))
    m.box(-sz, -sz * 0.4, -sz * 0.7, sz, sz * 0.6, sz * 0.7, R_GREY if k % 3 else R_BELLY, rot, (r * math.cos(a), sz * 0.25, r * math.sin(a)))
for k in range(3):                                         # verbogene Traeger
    a = rng.uniform(0, 2 * math.pi)
    m.box(-1.2, -1.2, -14, 1.2, 1.2, 14, R_STRUT, roty(a) @ rotx(rng.uniform(0.2, 0.6)), (8 * math.cos(a), 6, 8 * math.sin(a)))
m.write(os.path.join(FT, "introdecorubble.pie"), "page-1331-introvtol.png")

# schraeg steckendes Wrack: unser mittleres Panzerwrack gekippt und halb eingegraben
src = os.path.join(FT, "wreck_m2.pie")
made_wreck = False
if os.path.exists(src):
    L = open(src, encoding="latin-1").read().split("\n"); out = []; mode = 0
    R3 = rotx(math.radians(35)) @ roty(math.radians(20))
    for l in L:
        t = l.split()
        if t and t[0] == "POINTS": mode = 1; out.append(l); continue
        if t and t[0] in ("POLYGONS", "CONNECTORS", "LEVEL", "LEVELS"): mode = 0
        if mode == 1 and len(t) == 3:
            p = R3 @ np.array([float(v) for v in t]) + np.array([0, -10.0, 0])
            out.append("\t%.3f %.3f %.3f" % tuple(p)); continue
        out.append(l)
    open(os.path.join(FT, "introdecowreck.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out))
    made_wreck = True

F = json.load(open(os.path.join(ST, "features.json"), encoding="utf-8"))
F["IntroDecoLamp"] = {"id": "IntroDecoLamp", "name": "*Street Lamp*", "model": "introdecolamp.pie", "type": "BUILDING", "width": 1, "breadth": 1,
                      "hitpoints": 80, "armour": 4, "damageable": 1, "lineOfSight": 0, "startVisible": 0, "tileDraw": 1}
F["IntroDecoRubble"] = {"id": "IntroDecoRubble", "name": "*Rubble*", "model": "introdecorubble.pie", "type": "BOULDER", "width": 1, "breadth": 1,
                        "hitpoints": 200, "armour": 10, "damageable": 0, "lineOfSight": 0, "startVisible": 0, "tileDraw": 1}
if made_wreck:
    F["IntroDecoWreck"] = {"id": "IntroDecoWreck", "name": "*Wreck*", "model": "introdecowreck.pie", "type": "VEHICLE", "width": 1, "breadth": 1,
                           "hitpoints": 520, "armour": 10, "damageable": 1, "lineOfSight": 1, "startVisible": 0, "tileDraw": 1}
json.dump(F, open(os.path.join(ST, "features.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Intro-Schlachtfeld-Deko: Laterne, Truemmerhaufen%s" % (", schraeges Wrack" if made_wreck else ""))
