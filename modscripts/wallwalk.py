"""wallwalk.py OUT - (Wunsch 26.11.) Wehrgang fuer Scav-Mauern mit MG-Tuermen:
 "Bitte eine Verbindung der Metalltuerme mit MG und Schuetzen drauf, dass es direkt hinter die Mauern angeschlossen werden kann. Schau dir
  dazu das Scavenger-Kraftwerk ganz genau an. Dort gibt es bereits ein wundervolles Metall-Treppengestell/Plattform, das man super fuer
  eine Gehplattform direkt hinter einer ganzen Scavengermauer anbauen kann (so wie der Verteidigungsgang auf einer mittelalterlichen
  Burgmauer). Und ab und zu kann man einen dieser Tuerme bauen (mit passender Verbindung dann, keine Verbindung falls alleinstehend).
  Baue aus diesen Elementen alle Verbindungsstuecke wie bei allen Mauern, Sandsaecken und Hesco-Barrieren."
 - Scav-Mauer mit Wehrgang "A0BaBaWallWalk" (Typ WALL, Modelle gerade/Kreuz/T/L walk_h/x/t/l.pie): die Scav-Mauer (blbrbwl*) und oben
   darauf der Laufsteg des Scav-Kraftwerks (blbrbgen.pie): Riffelblech-Boden, auf beiden Seiten ueber die Mauer hinaus (wie ein Wehrgang
   auf der Mauerkrone), rotes Gelaender an beiden Kanten, Stahl-Konsolen unter dem Ueberstand - alles mit den Texturstuecken des
   Kraftwerks (Seite page-7-barbarians-arizona). Wird er auf eine bestehende Scav-Mauer gezogen, ersetzt er sie (structupgrades.json).
   Scav-Mauern und Wehrgang schliessen aneinander an (gleiche Mauerhoehe).
 - MG-Turm "A0BaBaWalkTower": Stahlgeruest aus den Kraftwerks-Seitenteilen (Kreuzverstrebung), Plattform in Wehrgang-Hoehe mit Gelaender,
   darauf der MG-Schuetze (BabaNestMG). Er verbindet sich mit Mauern/Wehrgang wie ein Mauerturm (combinesWithWall), allein steht er ohne
   Anschluesse.
 Freigeschaltet wie die Scav-Mauer (R-Sys-Spade1Mk1). NACH scavwalls/Mauer-Skripten (blbrbwl* muessen im Mod liegen).   wallwalk.py OUT"""
import sys, os, json
import numpy as np

OUT = sys.argv[1]
SD = os.path.join(OUT, "structs"); ST = os.path.join(OUT, "stats")
PAGE = "page-7-barbarians-arizona.png"

# Texturstuecke aus dem Kraftwerk (normiert 0..1, Seite 1024er): Riffelblech, Seitenteil (oben Gelaender, unten Kreuzverstrebung)
FLOOR = (0.278, 0.388, 0.433, 0.585)
SIDE_U0, SIDE_U1, SIDE_V0, SIDE_V1 = 0.097, 0.194, 0.229, 0.317
RAIL = (SIDE_U0, SIDE_V0, SIDE_U1, SIDE_V0 + (SIDE_V1 - SIDE_V0) * 0.30)      # rotes Gelaender (oberes Drittel)
FRAME = (SIDE_U0, SIDE_V0 + (SIDE_V1 - SIDE_V0) * 0.34, SIDE_U1, SIDE_V1)       # Kreuzverstrebung (untere zwei Drittel)
EDGE = (0.098, 0.232, 0.19, 0.236)                                               # duenne Kante (Gelaender-Holm)

WALL_H = 38.0        # Hoehe der Scav-Mauer (blbrbwlh)
DECK_Y = 38.5        # Laufsteg auf der Mauerkrone
DECK_T = 2.0         # Blechstaerke
DECK_W = 22.0        # halbe Breite des Stegs (Mauer +-7 -> Ueberstand 15)
RAIL_H = 12.0        # Gelaenderhoehe
HALF = 64.0


def find(name):
    for d in (SD, "/tmp/claude-0/cmp/base/structs"):
        for f in os.listdir(d):
            if f.lower() == name.lower():
                return os.path.join(d, f)
    raise SystemExit("wallwalk: Modell fehlt " + name)


def load_pie(path):
    """-> Punkte, Polygone (Indizes, UV normiert)"""
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = int(L[0].split()[1])
    tw = th = 1.0
    for l in L:
        p = l.split()
        if p[:1] == ["TEXTURE"] and ver == 2 and len(p) >= 5:
            tw, th = float(p[3]) or 256.0, float(p[4]) or 256.0
    i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
    pts = [tuple(map(float, L[i + 1 + q].split()[:3])) for q in range(n)]
    j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
    pol = []
    for q in range(m):
        p = L[j + 1 + q].split(); c = int(p[1])
        idx = [int(v) for v in p[2:2 + c]]
        uv = list(map(float, p[2 + c:2 + 3 * c]))
        if ver == 2: uv = [u / tw if k % 2 == 0 else u / th for k, u in enumerate(uv)]
        for t in range(1, c - 1):   # Faecher in Dreiecke
            pol.append(((idx[0], idx[t], idx[t + 1]), ((uv[0], uv[1]), (uv[2 * t], uv[2 * t + 1]), (uv[2 * t + 2], uv[2 * t + 3]))))
    return pts, pol


class Model:
    def __init__(self):
        self.pts = []; self.pol = []

    def add_pie(self, pts, pol):
        base = len(self.pts)
        self.pts += list(pts)
        for idx, uvs in pol:
            self.pol.append((tuple(i + base for i in idx), uvs))

    def p(self, v):
        self.pts.append(tuple(float(c) for c in v)); return len(self.pts) - 1

    def quad(self, A, B, C, D, uv, out=None, both=False):
        u0, v0, u1, v1 = uv
        ids = [self.p(A), self.p(B), self.p(C), self.p(D)]
        tx = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        for (i, j, k) in ((0, 1, 2), (0, 2, 3)):
            tri = [i, j, k]
            if out is not None:
                P0, P1, P2 = (np.array(self.pts[ids[t]]) for t in tri)
                if np.dot(np.cross(P1 - P0, P2 - P0), out) < 0: tri = [i, k, j]
            self.pol.append((tuple(ids[t] for t in tri), tuple(tx[t] for t in tri)))
            if both:
                self.pol.append((tuple(ids[t] for t in (tri[0], tri[2], tri[1])), tuple(tx[t] for t in (tri[0], tri[2], tri[1]))))

    def text(self, connectors=None):
        L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        L += ["\t%.2f %.2f %.2f" % p for p in self.pts]
        L += ["POLYGONS %d" % len(self.pol)]
        for idx, uvs in self.pol:
            L.append("\t200 3 %d %d %d %s" % (idx[0], idx[1], idx[2], " ".join("%.5f %.5f" % uv for uv in uvs)))
        if connectors:
            L += ["CONNECTORS %d" % len(connectors)] + ["\t%d %d %d" % c for c in connectors]
        return "\n".join(L) + "\n"


def slab(m, x0, x1, z0, z1):
    """Riffelblech-Boden mit Kanten"""
    y0, y1 = DECK_Y, DECK_Y + DECK_T
    m.quad((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1), FLOOR, (0, 1, 0))
    m.quad((x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0), FLOOR, (0, -1, 0))
    m.quad((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), EDGE, (0, 0, -1))
    m.quad((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1), EDGE, (0, 0, 1))
    m.quad((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1), EDGE, (-1, 0, 0))
    m.quad((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0), EDGE, (1, 0, 0))


def rail(m, A, B):
    """Gelaender von A nach B (Punkte auf der Stegkante, y = Deck), beidseitig sichtbar"""
    y0 = DECK_Y + DECK_T; y1 = y0 + RAIL_H
    (ax, az), (bx, bz) = A, B
    L = max(1.0, np.hypot(bx - ax, bz - az))
    reps = max(1, int(round(L / 22.0)))
    for r in range(reps):   # je Abschnitt das ganze Gelaender-Stueck (Textur nicht ueber den Ausschnitt hinaus)
        f0, f1 = r / reps, (r + 1) / reps
        P0 = (ax + (bx - ax) * f0, az + (bz - az) * f0); P1 = (ax + (bx - ax) * f1, az + (bz - az) * f1)
        m.quad((P0[0], y0, P0[1]), (P1[0], y0, P1[1]), (P1[0], y1, P1[1]), (P0[0], y1, P0[1]), RAIL, both=True)


def bracket(m, x, z, nx, nz):
    """Konsole unter dem Ueberstand: schraeges Seitenteil von der Mauerwand (7) zur Stegkante, nach aussen (nx, nz)"""
    t = (-nz, nx)   # quer
    w = 1.6
    a = (x + nx * 7.0, z + nz * 7.0); b = (x + nx * (DECK_W - 1.0), z + nz * (DECK_W - 1.0))
    m.quad((a[0] - t[0] * w, WALL_H - 14.0, a[1] - t[1] * w), (a[0] + t[0] * w, WALL_H - 14.0, a[1] + t[1] * w),
           (b[0] + t[0] * w, DECK_Y, b[1] + t[1] * w), (b[0] - t[0] * w, DECK_Y, b[1] - t[1] * w), FRAME, both=True)


ARMVEC = {"+x": (1, 0), "-x": (-1, 0), "+z": (0, 1), "-z": (0, -1)}


def walk(wall_pie, arms):
    m = Model()
    pts, pol = load_pie(find(wall_pie))
    m.add_pie(pts, pol)
    # Mitte
    slab(m, -DECK_W, DECK_W, -DECK_W, DECK_W)
    for arm in arms:
        dx, dz = ARMVEC[arm]
        if dx: slab(m, min(dx * DECK_W, dx * HALF), max(dx * DECK_W, dx * HALF), -DECK_W, DECK_W)
        else: slab(m, -DECK_W, DECK_W, min(dz * DECK_W, dz * HALF), max(dz * DECK_W, dz * HALF))
    # Gelaender: an jedem Arm beide Laengskanten; an der Mitte die Seiten ohne Arm
    for arm in arms:
        dx, dz = ARMVEC[arm]
        for s in (-1, 1):
            if dx: rail(m, (dx * DECK_W, s * DECK_W), (dx * HALF, s * DECK_W))
            else: rail(m, (s * DECK_W, dz * DECK_W), (s * DECK_W, dz * HALF))
        # Konsolen unter dem Ueberstand (zwei je Arm und Seite)
        for f in (0.45, 0.85):
            px, pz = dx * HALF * f, dz * HALF * f
            for s in (-1, 1):
                if dx: bracket(m, px, pz, 0, s)
                else: bracket(m, px, pz, s, 0)
    for side, (dx, dz) in ARMVEC.items():
        if side in arms: continue
        if dx: rail(m, (dx * DECK_W, -DECK_W), (dx * DECK_W, DECK_W))
        else: rail(m, (-DECK_W, dz * DECK_W), (DECK_W, dz * DECK_W))
    return m


MODELS = {"walk_h.pie": ("blbrbwlh.pie", ("-x", "+x")), "walk_x.pie": ("blbrbwlx.pie", ("-x", "+x", "+z", "-z")),
          "walk_t.pie": ("blbrbwlt.pie", ("-x", "+x", "+z")), "walk_l.pie": ("blbrbwll.pie", ("-x", "+z"))}
for name, (wp, arms) in MODELS.items():
    open(os.path.join(SD, name), "w", encoding="latin-1", newline="").write(walk(wp, arms).text())

# ------------------------------------------------------------------ MG-Turm: Stahlgeruest, Plattform in Wehrgang-Hoehe, MG-Schuetze
T = Model()
TW = 26.0
for (nx, nz) in ((0, -1), (1, 0), (0, 1), (-1, 0)):
    tx, tz = -nz, nx
    c = (nx * (TW - 2.0), nz * (TW - 2.0))
    A = (c[0] - tx * (TW - 2.0), 0.0, c[1] - tz * (TW - 2.0)); B = (c[0] + tx * (TW - 2.0), 0.0, c[1] + tz * (TW - 2.0))
    u0, v0, u1, v1 = FRAME
    T.quad(A, B, (B[0], DECK_Y, B[2]), (A[0], DECK_Y, A[2]), (u0, v0, u0 + (u1 - u0) * 1.0, v1), both=True)
    # Eckpfosten
    for e in (A, B):
        T.quad((e[0] - 1.2, 0.0, e[2]), (e[0] + 1.2, 0.0, e[2]), (e[0] + 1.2, DECK_Y, e[2]), (e[0] - 1.2, DECK_Y, e[2]), EDGE, both=True)
        T.quad((e[0], 0.0, e[2] - 1.2), (e[0], 0.0, e[2] + 1.2), (e[0], DECK_Y, e[2] + 1.2), (e[0], DECK_Y, e[2] - 1.2), EDGE, both=True)
slab(T, -TW, TW, -TW, TW)
for (a, b) in (((-TW, -TW), (TW, -TW)), ((TW, -TW), (TW, TW)), ((TW, TW), (-TW, TW)), ((-TW, TW), (-TW, -TW))):
    rail(T, a, b)
open(os.path.join(SD, "walktower.pie"), "w", encoding="latin-1", newline="").write(T.text([(0, 0, int(DECK_Y + DECK_T))]))

# ------------------------------------------------------------------ Werte
sp = os.path.join(ST, "structure.json"); S = json.load(open(sp, encoding="utf-8"))
e = dict(S["A0BaBaHorizontalWall"])
e.update({"id": "A0BaBaWallWalk", "name": "Scavenger Wall with Walkway", "structureModel": list(MODELS),
          "hitpoints": int(e.get("hitpoints", 100) * 1.4), "buildPower": int(e.get("buildPower", 10)) + 8,
          "buildPoints": int(e.get("buildPoints", 10)) + 15})
S["A0BaBaWallWalk"] = e
base = S.get("A0BaBaGunTower") or S["A0BaBaFlameTower"]
t = dict(base)
t.update({"id": "A0BaBaWalkTower", "name": "Scavenger MG Platform Tower", "structureModel": ["walktower.pie"], "weapons": ["BabaNestMG"],
          "combinesWithWall": True, "hitpoints": 220, "buildPower": 70, "buildPoints": 40, "type": "DEFENSE", "strength": "MEDIUM"})
S["A0BaBaWalkTower"] = t
# (Wunsch 26.11. "Sandsack-Verbindung zur Raketen-Grube", Screenshot 25.11. 19:02): die Scav-Raketen-Grube (EXROCKET, alle Drehungen)
# verbindet sich mit angrenzenden Mauern (Sandsack-, Scav-, Hesco-Mauer, Wehrgang) wie ein Mauerturm - die Mauer laeuft bis an die Grube
nrp = 0
for k, v in S.items():
    if k.startswith("A0BaBaRocketPit"):
        v["combinesWithWall"] = True; nrp += 1
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
up = os.path.join(ST, "structupgrades.json")
U = json.load(open(up, encoding="utf-8")) if os.path.exists(up) else {}
U["A0BaBaWallWalk"] = "A0BaBaHorizontalWall"
json.dump(U, open(up, "w", encoding="utf-8"), indent="\t")
rp = os.path.join(ST, "research.json"); R = json.load(open(rp, encoding="utf-8"))
res = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
for sid in ("A0BaBaWallWalk", "A0BaBaWalkTower"):
    if sid not in res: res.append(sid)
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Raketen-Gruben mit Mauer-Anschluss: %d" % nrp)
print("Wehrgang: A0BaBaWallWalk (Scav-Mauer + Laufsteg/Gelaender/Konsolen aus dem Scav-Kraftwerk, 4 Verbindungsstuecke), "
      "MG-Turm A0BaBaWalkTower (Stahlgeruest + Plattform + MG-Schuetze, verbindet sich wie ein Mauerturm)")
