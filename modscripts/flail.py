"""flail.py OUT - Wunsch 17.11. 19:36: "Zusaetzlich fuer Panzer 'Minenraeumer' (diese Spindeln mit Ketten, die es zum Vorschnallen vor die
Panzer gab/gibt). Ich stelle mir gerade Python-Ketten-Minenraeumer vor. Das als Systemturm hinzufuegen."
 - components/weapons/modflail*.pie: Minenraeumer-Ausleger wie beim Sherman Crab: zwei Arme vom Bug nach vorn, quer davor die
   Walze (12-kantig) mit Lagerscheiben in Warnfarben, daran 22 Kettenstraenge (abwechselnd vor/zurueck geschwungen), Querstrebe;
   Arme in Spielerfarbe. (20:06) Die Engine setzt sie vor den Bug JEDES Rumpfes und laesst die Walze beim Minenraeumen drehen.
 - Systemturm "MineFlail" (Mine Flail) als ECM-Bauteil (Systemturm im Konstruktionsmenue, Einheit = Systemeinheit ohne Waffe).
   Die Engine (modmines) laesst Minen vor dem Bug eines Raeumers kontrolliert explodieren (kaum Schaden am Raeumer).
 - Vorlage "Python Mine Flail" (Python-Rumpf, Ketten, Minenraeumer) - fuer alle Spieler baubar (modsetup.js).
Laeuft NACH ships.py.   flail.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages"); WD = os.path.join(OUT, "components", "weapons")
os.makedirs(WD, exist_ok=True)
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
PAGE_NO = 1323
PAGE = "page-%d-flail.png" % PAGE_NO

# ---------------------------------------------------------------- Textur 128 x 128
S = 128
rng = np.random.default_rng(1323)
tex = np.zeros((S, S, 3), np.float32)
tex[0:64, 0:64] = np.array((118, 120, 104)) * (0.88 + 0.12 * rng.random((64, 64, 1)))          # Arme (Stahl, Spielerfarbe)
drum = np.array((70, 72, 74)) * (0.85 + 0.15 * rng.random((64, 64, 1)))                          # Walze
drum[:, ::8] *= 0.75; drum[::16, :] *= 0.8
tex[0:64, 64:128] = drum
links = np.full((32, 128, 3), (40, 40, 42), np.float32)                                          # Kettenglieder
for y in range(32):
    for x in range(128):
        if (y % 8) in (1, 2, 5, 6) and (x % 6) in (1, 2, 3, 4): links[y, x] = (96, 94, 90)
tex[64:96] = links
haz = np.zeros((32, 128, 3), np.float32)                                                          # Warnstreifen
yy, xx = np.mgrid[0:32, 0:128]
haz[((xx + yy) // 6) % 2 == 0] = (230, 190, 30); haz[((xx + yy) // 6) % 2 == 1] = (25, 25, 25)
tex[96:128] = haz
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
tcm = np.zeros((S, S), np.uint8); tcm[4:60, 4:60] = 200
Image.fromarray(tcm, "L").convert("RGB").save(os.path.join(TP, "page-%d_tcmask.png" % PAGE_NO))
U_ARM, U_DRUM, U_CHAIN, U_HAZ = (0.02, 0.48, 0.02, 0.48), (0.52, 0.98, 0.02, 0.48), (0.0, 1.0, 0.51, 0.74), (0.0, 1.0, 0.76, 0.99)

# (Wunsch 17.11. 20:06) "Es sollte eigentlich nur der Systemturm-Zusatz sein, der an JEDEN Rumpf drangebaut werden kann, immer vorne am
# Rumpf. Und drehen sollte er sich, nachdem bei der Einheit auf Minen raeumen geklickt wurde." -> Die Engine (modflail) setzt die Modelle
# nicht auf den Turm-Anschluss, sondern vor den Bug (Ursprung = Bugspitze am Boden, vorn = -z) und skaliert sie auf die Fahrzeugbreite
# (Masse hier fuer halbe Breite 20,5 = Python-Ketten). Drei Modelle:
#   modflail.pie        Ausleger + Walze + haengende Ketten (steht still; auch fuer Konstruktionsmenue und Sprites)
#   modflail_arms.pie   nur Ausleger (wenn die Walze dreht)
#   modflail_spin.pie   Walze + abstehende Ketten, Ursprung auf der Walzenachse (die Engine dreht es um die Querachse)
DRUM_Y, DRUM_Z = 8.0, -14.0          # Walzenachse relativ zur Bugspitze am Boden
DRUM_R, DRUM_HALF = 2.6, 21.5        # breiter als die Ketten (wie beim Sherman Crab)
N = 12

def uvr(r, fu0, fv0, fu1, fv1):
    u0, u1, v0, v1 = r
    return (u0 + (u1 - u0) * fu0, v0 + (v1 - v0) * fv0), (u0 + (u1 - u0) * fu1, v0 + (v1 - v0) * fv1)

class Mesh:
    def __init__(self): self.pts, self.polys = [], []
    def P(self, p):
        self.pts.append(tuple(float(v) for v in p)); return len(self.pts) - 1
    def face(self, vs, uvs, outward=None, twosided=False):
        a, b, c = (np.array(self.pts[i]) for i in vs[:3])
        n = np.cross(b - a, c - a)
        if outward is not None and np.dot(n, outward) < 0: vs = vs[::-1]; uvs = uvs[::-1]
        for v_, u_ in [(vs, uvs)] + ([(vs[::-1], uvs[::-1])] if twosided else []):
            for t in ((0, 1, 2), (0, 2, 3)) if len(v_) == 4 else ((0, 1, 2),):
                self.polys.append(([v_[k] for k in t], [u_[k] for k in t]))
    def beam(self, p0, p1, w, h, region):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = p1 - p0; d /= np.linalg.norm(d)
        up = np.array([0.0, 1.0, 0.0]); side = np.cross(d, up)
        if np.linalg.norm(side) < 1e-6: side = np.array([1.0, 0.0, 0.0])
        side /= np.linalg.norm(side); up = np.cross(side, d)
        cs = []
        for e in (p0, p1):
            for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                cs.append(self.P(e + side * sx * w / 2 + up * sy * h / 2))
        a, b = cs[:4], cs[4:]
        (u0, v0), (u1, v1) = uvr(region, 0, 0, 1, 1)
        uv = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
        mid0 = (p0 + p1) / 2
        for k in range(4):
            q = [a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]]
            face_c = sum(np.array(self.pts[i]) for i in q) / 4
            self.face(q, uv, outward=face_c - mid0)
        self.face(a, uv, outward=-d); self.face(b, uv, outward=d)
    def drum(self, c):
        c = np.array(c, float)
        ring = lambda x, r: [self.P(c + np.array([x, r * math.cos(2 * math.pi * k / N), r * math.sin(2 * math.pi * k / N)])) for k in range(N)]
        L_, R_ = ring(-DRUM_HALF, DRUM_R), ring(DRUM_HALF, DRUM_R)
        for k in range(N):
            (u0, v0), (u1, v1) = uvr(U_DRUM, k / N, 0, (k + 1) / N, 1)
            q = [L_[k], L_[(k + 1) % N], R_[(k + 1) % N], R_[k]]
            mid = (np.array(self.pts[L_[k]]) + np.array(self.pts[R_[(k + 1) % N]])) / 2 - c; mid[0] = 0
            self.face(q, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], outward=mid)
        for x, sd in ((-DRUM_HALF, -1), (DRUM_HALF, 1)):     # Walzen-Stirnflaechen
            cc = self.P(c + np.array([x, 0, 0])); rr = ring(x, DRUM_R)
            for k in range(N):
                self.face([cc, rr[k], rr[(k + 1) % N]], [(0.75, 0.25), (0.6, 0.1), (0.9, 0.1)], outward=np.array([sd, 0.0, 0.0]))
    def chain(self, top, bot, i):
        w = 0.7
        a, b, c_, d = self.P(top + [-w, 0, 0]), self.P(top + [w, 0, 0]), self.P(bot + [w, 0, 0]), self.P(bot + [-w, 0, 0])
        fu = (i % 4) / 4.0
        (u0, v0), (u1, v1) = uvr(U_CHAIN, fu, 0, fu + 0.06, 1)
        self.face([a, b, c_, d], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], twosided=True)
    def write(self, name):
        out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.polys))
        for tri, uv in self.polys:
            out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
        open(os.path.join(WD, name), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
        return len(self.pts), len(self.polys)

def arms(m):
    for sx in (-1, 1):
        m.beam((sx * 12.0, 11.0, 6.0), (sx * 20.6, DRUM_Y, DRUM_Z), 2.2, 2.6, U_ARM)          # Ausleger bis an die Walzenenden
        m.beam((sx * 9.0, 14.5, 12.0), (sx * 15.8, 9.8, -2.0), 1.3, 1.3, U_DRUM)              # Hydraulikstrebe
        # Lagerscheibe in Warnfarben aussen an der Walze
        x = sx * (DRUM_HALF + 0.7); c = np.array([x, DRUM_Y, DRUM_Z]); cc = m.P(c)
        disc = [m.P(c + np.array([0, (DRUM_R + 1.4) * math.cos(2 * math.pi * k / N), (DRUM_R + 1.4) * math.sin(2 * math.pi * k / N)])) for k in range(N)]
        for k in range(N):
            a_ = 2 * math.pi * k / N; b_ = 2 * math.pi * (k + 1) / N
            uv = [(0.5, 0.88), (0.5 + 0.45 * math.cos(a_), 0.88 + 0.1 * math.sin(a_)), (0.5 + 0.45 * math.cos(b_), 0.88 + 0.1 * math.sin(b_))]
            m.face([cc, disc[k], disc[(k + 1) % N]], uv, outward=np.array([sx, 0.0, 0.0]), twosided=True)
    m.beam((-12.0, 11.0, 6.0), (12.0, 11.0, 6.0), 2.0, 2.0, U_ARM)                              # Querstrebe am Bug
    m.beam((-10.0, 9.0, 3.0), (10.0, 9.0, 3.0), 1.6, 3.0, U_ARM)                                # Halteplatte

XS = [-DRUM_HALF + 0.8 + i * (2 * DRUM_HALF - 1.6) / 21 for i in range(22)]
still = Mesh(); arms(still); still.drum((0, DRUM_Y, DRUM_Z))
for i, x in enumerate(XS):                    # haengende Ketten, abwechselnd nach vorn/hinten geschwungen, bis zum Boden
    sw = (2.2 if i % 2 == 0 else -1.4) + (i % 3) * 0.5
    still.chain(np.array([x, DRUM_Y - DRUM_R * 0.8, DRUM_Z - DRUM_R * 0.5]), np.array([x, 0.25, DRUM_Z - sw]), i)
arm = Mesh(); arms(arm)
spin = Mesh(); spin.drum((0, 0, 0))
for i, x in enumerate(XS):                    # Fliehkraft: Ketten stehen ab (versetzte Winkel, leicht nachgezogen) - schlagen knapp in den Boden
    th = i * 2.39996
    r0, r1 = DRUM_R, DRUM_R + 7.4
    top = np.array([x, r0 * math.cos(th), r0 * math.sin(th)])
    bot = np.array([x, r1 * math.cos(th - 0.35), r1 * math.sin(th - 0.35)])
    spin.chain(top, bot, i)
n1 = still.write("modflail.pie"); n2 = arm.write("modflail_arms.pie"); n3 = spin.write("modflail_spin.pie")

# ---------------------------------------------------------------- Systemturm + Vorlage
E, T = J("ecm"), J("templates")
E["MineFlail"] = {"buildPoints": 500, "buildPower": 90, "designable": 1, "droidType": "DROID_ECM", "hitpoints": 260, "id": "MineFlail",
                  "location": "TURRET", "name": "Mine Flail", "range": 0, "sensorModel": "modflail.pie", "weight": 1800}
W("ecm", E)
prop = "tracked01"
made = []
if "Body11ABT" in J("body"):
    T["PythonMineFlail"] = {"available": True, "body": "Body11ABT", "ecm": "MineFlail", "id": "PythonMineFlail", "name": "Python Mine Flail",
                            "propulsion": prop, "type": "ECM"}
    made.append("Python Mine Flail")
W("templates", T)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Minenraeumer (17.11.)\n' % x for x in ("MineFlail", "Body11ABT", prop))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Minenraeumer: modflail.pie %s, modflail_arms.pie %s, modflail_spin.pie %s (Punkte, Dreiecke), Systemturm MineFlail, Vorlagen %s" % (n1, n2, n3, ", ".join(made)))
