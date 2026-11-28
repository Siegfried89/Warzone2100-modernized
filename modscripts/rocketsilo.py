"""rocketsilo.py OUT - Wunsch 17.11. 20:56: Raketensilo, Rakete, Cyborg-Pioniere fliegen damit in den Orbit (Engine modrocket).
(21:08/21:09) Rakete im Starship-Stil (schwarz, glaenzend), Silo = Nexus-Silo aus Kampagne 3, aus dem sie hervorsteigt.
 - structs/modrocketsilo.pie: achteckiger Betonring mit dunklem Schacht, zwei aufgeklappte rostige Luken mit Warnstreifen, Startturm aus
   rostigem Stahl (Gitterturm mit zwei Haltearmen und Scheinwerfern), daneben zwei liegende Treibstofftanks.
 - effects/modrocket.pie: Scav-Rakete aus Oeltanks: untere Stufe ausgebleichtes Rot mit Rost und Schweissnaehten, vier Blechflossen,
   drei Duesen, obere Stufe weiss-rostig, Kapsel mit Bullauge und Spielerfarben-Band, Spitze. Hoehe 230 (die Engine faehrt sie beim Bau
   aus dem Silo hoch und laesst sie beim Start aufsteigen).
 - Textur page-1326-rocket.png (+ tcmask), Bauwerk A0RocketSilo (braucht Strom), Forschung R-Sys-RocketSilo (nach R-Sys-Engineering01)."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages")
for d in ("structs", "effects"): os.makedirs(os.path.join(OUT, d), exist_ok=True)
PAGE_NO = 1326
PAGE = "page-%d-rocket.png" % PAGE_NO

# ---------------------------------------------------------------- Textur 256 x 256 (+ Glanzkarte): (21:08) "eher wie Elon Musks Starship,
# schwarz und in der Sonne glaenzend" -> schwarze Hitzeschutz-Kacheln (Sechsecke) mit feinen Fugen, Edelstahl-Naehte, Duesen, Gitterflossen
S = 256
rng = np.random.default_rng(PAGE_NO)
tex = np.zeros((S, S, 3), np.float32)
spec = np.zeros((S, S), np.float32)
tcm = np.zeros((S, S), np.uint8)
def region(x0, y0, x1, y1, col, noise=0.04, shine=0.5):
    tex[y0:y1, x0:x1] = np.array(col, np.float32) * (1 - noise + noise * 2 * rng.random((y1 - y0, x1 - x0, 1)))
    spec[y0:y1, x0:x1] = shine
    return (x0 / S + 0.003, x1 / S - 0.003, y0 / S + 0.003, y1 / S - 0.003)
def hexes(x0, y0, x1, y1, size=4.2):
    yy, xx = np.mgrid[y0:y1, x0:x1].astype(float)
    q = (xx * math.sqrt(3) / 3 - yy / 3) / size; r = yy * 2 / 3 / size
    # naechstes Sechseck-Zentrum (Wuerfel-Rundung)
    xq, zq = q, r; yq = -xq - zq
    rx, ry, rz = np.round(xq), np.round(yq), np.round(zq)
    dx, dy, dz = np.abs(rx - xq), np.abs(ry - yq), np.abs(rz - zq)
    edge = np.maximum(np.maximum(dx, dy), dz)
    seam = edge > 0.42
    v = (rng.random((y1 - y0, x1 - x0)) * 0.08)
    tile = (np.sin(rx * 12.9898 + rz * 78.233) * 43758.5453) % 1.0
    base = 18 + tile * 10
    blk = np.stack([base, base, base + 2], -1) * (1 + v[..., None])
    blk[seam] = (38, 38, 42)
    tex[y0:y1, x0:x1] = blk
    spec[y0:y1, x0:x1] = np.where(seam, 0.35, 0.95)
    return (x0 / S + 0.003, x1 / S - 0.003, y0 / S + 0.003, y1 / S - 0.003)
U_TILE = hexes(0, 0, 160, 128)                                                       # Hitzeschutz-Kacheln (schwarz, glaenzend)
U_STEEL = region(160, 0, 256, 64, (176, 180, 186), 0.05, 1.0)                        # Edelstahl (Naehte, Ringe)
for y in range(0, 64, 16): tex[y:y + 1, 160:256] *= 0.75
U_DARK = region(160, 64, 256, 128, (30, 30, 34), 0.05, 0.8)                          # schwarzer Stahl (Klappen, Ring)
U_ENGINE = region(0, 128, 64, 192, (52, 50, 50), 0.08, 0.6)                          # Triebwerksglocken
yy, xx = np.mgrid[128:192, 0:64]; tex[128:192, 0:64][np.hypot(xx - 32, yy - 160) < 18] = (90, 60, 40)
U_GRID = region(64, 128, 128, 192, (120, 122, 128), 0.04, 0.9)                       # Gitterflossen
yy, xx = np.mgrid[128:192, 64:128]; tex[128:192, 64:128][((xx % 8) < 2) | ((yy % 8) < 2)] = (30, 30, 32)
U_TEAM = region(128, 128, 192, 192, (210, 210, 210), 0.02, 0.9); tcm[128:192, 128:192] = 230   # Spielerfarbe (Streifen)
U_GLOW = region(192, 128, 256, 192, (255, 190, 90), 0.02, 0.2)                       # Duesen-Inneres (heiss)
U_RUST = U_DARK; U_HAZ = U_TEAM; U_BLACK = U_ENGINE; U_LAMP = U_GLOW
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
Image.fromarray(np.clip(spec * 255, 0, 255).astype(np.uint8), "L").convert("RGB").save(os.path.join(TP, "page-%d-rocket_sm.png" % PAGE_NO))
Image.fromarray(tcm, "L").convert("RGB").save(os.path.join(TP, "page-%d_tcmask.png" % PAGE_NO))

# ---------------------------------------------------------------- Bausteine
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
    def frustum(self, cx, cz, y0, r0, y1, r1, reg, n=12, cap_top=False, cap_bottom=False, ox=0.0):
        """Kegelstumpf/Zylinder um die senkrechte Achse"""
        u0, u1, v0, v1 = reg
        lo = [self.P((cx + r0 * math.cos(2 * math.pi * k / n), y0, cz + r0 * math.sin(2 * math.pi * k / n))) for k in range(n)]
        hi = [self.P((cx + r1 * math.cos(2 * math.pi * k / n), y1, cz + r1 * math.sin(2 * math.pi * k / n))) for k in range(n)]
        for k in range(n):
            q = [lo[k], lo[(k + 1) % n], hi[(k + 1) % n], hi[k]]
            a0 = u0 + (u1 - u0) * k / n; a1 = u0 + (u1 - u0) * (k + 1) / n
            ang = 2 * math.pi * (k + 0.5) / n
            self.face(q, [(a0, v1), (a1, v1), (a1, v0), (a0, v0)], outward=np.array((math.cos(ang), 0.2, math.sin(ang))))
        if cap_top:
            c = self.P((cx, y1, cz))
            for k in range(n): self.face([c, hi[k], hi[(k + 1) % n]], [(u0, v0), (u1, v0), (u1, v1)], outward=np.array((0, 1.0, 0)))
        if cap_bottom:
            c = self.P((cx, y0, cz))
            for k in range(n): self.face([c, lo[k], lo[(k + 1) % n]], [(u0, v0), (u1, v0), (u1, v1)], outward=np.array((0, -1.0, 0)))
    def hcyl(self, x0, x1, cy, cz, r, reg, n=10):
        """liegender Zylinder entlang x"""
        u0, u1, v0, v1 = reg
        L = [self.P((x0, cy + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n))) for k in range(n)]
        R = [self.P((x1, cy + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n))) for k in range(n)]
        for k in range(n):
            q = [L[k], L[(k + 1) % n], R[(k + 1) % n], R[k]]
            ang = 2 * math.pi * (k + 0.5) / n
            a0 = u0 + (u1 - u0) * k / n; a1 = u0 + (u1 - u0) * (k + 1) / n
            self.face(q, [(a0, v1), (a1, v1), (a1, v0), (a0, v0)], outward=np.array((0, math.cos(ang), math.sin(ang))))
        for x, sd, ring in ((x0, -1, L), (x1, 1, R)):
            c = self.P((x, cy, cz))
            for k in range(n): self.face([c, ring[k], ring[(k + 1) % n]], [(u0, v0), (u1, v0), (u1, v1)], outward=np.array((sd, 0, 0.0)))
    def box(self, x0, y0, z0, x1, y1, z1, reg, top=None):
        c = [self.P((x, y, z)) for y in (y0, y1) for z in (z0, z1) for x in (x0, x1)]
        u0, u1, v0, v1 = reg
        uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        for idx, nrm in (([0, 1, 5, 4], (0, 0, -1)), ([2, 3, 7, 6], (0, 0, 1)), ([0, 2, 6, 4], (-1, 0, 0)), ([1, 3, 7, 5], (1, 0, 0))):
            self.face([c[i] for i in idx], uv, outward=np.array(nrm, float))
        t = top or reg
        self.face([c[4], c[5], c[7], c[6]], [(t[0], t[3]), (t[1], t[3]), (t[1], t[2]), (t[0], t[2])], outward=np.array((0, 1.0, 0)))
    def beam(self, p0, p1, w, reg):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d = p1 - p0; d /= np.linalg.norm(d)
        up = np.array([0.0, 1.0, 0.0]) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
        side = np.cross(d, up); side /= np.linalg.norm(side); up = np.cross(side, d)
        cs = [self.P(e + side * sx * w / 2 + up * sy * w / 2) for e in (p0, p1) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        a, b = cs[:4], cs[4:]
        u0, u1, v0, v1 = reg
        mid = (p0 + p1) / 2
        for k in range(4):
            q = [a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]]
            fc = sum(np.array(self.pts[i]) for i in q) / 4
            self.face(q, [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], outward=fc - mid)
    def write(self, path, typ="10200"):
        out = ["PIE 3", "TYPE %s" % typ, "TEXTURE 0 %s 0 0" % PAGE, "SPECULARMAP 0 page-%d-rocket_sm.png" % PAGE_NO, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.polys))
        for tri, uv in self.polys:
            out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
        open(os.path.join(OUT, path), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
        return len(self.pts), len(self.polys)

# ---------------------------------------------------------------- Rakete im Starship-Stil (Ursprung = Fuss, Mitte): Super-Heavy-Booster +
# Starship, Hoehe 300, Radius 16. Schwarz glaenzend mit Edelstahl-Naehten, Gitterflossen, Klappen, Triebwerksring.
RAD = 16.0
N = 18
NOSE_Y, NOSE_H = 252.0, 36.0
def build_rocket(R, booster=True, ship=True, nose=True):
    if booster:
        R.frustum(0, 0, 0, RAD * 0.92, 6, RAD, U_DARK, N, cap_bottom=True)            # Triebwerks-Schuerze
        for k in range(13):                                                           # Triebwerksring (13 aussen) + 3 innen
            a = 2 * math.pi * k / 13
            R.frustum(11.5 * math.cos(a), 11.5 * math.sin(a), -6, 2.6, 2, 1.8, U_ENGINE, 6)
        for k in range(3):
            a = 2 * math.pi * k / 3
            R.frustum(4.5 * math.cos(a), 4.5 * math.sin(a), -7, 3.0, 2, 2.0, U_ENGINE, 6)
        R.frustum(0, 0, 6, RAD, 146, RAD, U_TILE, N, cap_top=not ship)                # Booster
        for y in (40.0, 90.0, 140.0):
            R.frustum(0, 0, y, RAD + 0.4, y + 1.2, RAD + 0.4, U_STEEL, N)             # Edelstahl-Naehte
        for k in range(4):                                                           # Gitterflossen oben am Booster
            a = 2 * math.pi * (k + 0.5) / 4
            ca, sa = math.cos(a), math.sin(a); tx, tz = -sa, ca
            c0 = np.array((ca * (RAD + 0.5), 128.0, sa * (RAD + 0.5))); c1 = c0 + np.array((ca * 10, 0, sa * 10))
            p = [R.P(c0 + np.array((tx * 5, 0, tz * 5))), R.P(c1 + np.array((tx * 5, 0, tz * 5))), R.P(c1 + np.array((tx * 5, 12, tz * 5))), R.P(c0 + np.array((tx * 5, 12, tz * 5)))]
            R.face(p, [(U_GRID[0], U_GRID[3]), (U_GRID[1], U_GRID[3]), (U_GRID[1], U_GRID[2]), (U_GRID[0], U_GRID[2])], twosided=True)
    if ship:
        R.frustum(0, 0, 146, RAD, 156, RAD, U_DARK, N, cap_bottom=not booster)        # Heissstufen-Ring
        R.frustum(0, 0, 151, RAD + 0.6, 153, RAD + 0.6, U_TEAM, N)                    # Spielerfarben-Streifen
        R.frustum(0, 0, 156, RAD, 252, RAD, U_TILE, N, cap_top=not nose)              # Starship (Rumpf)
        for y in (190.0, 230.0):
            R.frustum(0, 0, y, RAD + 0.4, y + 1.2, RAD + 0.4, U_STEEL, N)
        for side in (-1, 1):
            flap(R, 160, 200, 7, 5, 11, side)                                         # hintere Klappen (gross)
    if nose:
        # (21:14) "Die Spitze ist bei Starship sehr weich" -> stumpfe, runde Nase (Ellipsenbogen statt Spitzkegel)
        prof = [(NOSE_Y + NOSE_H * t, RAD * math.sqrt(max(0.0, 1 - t ** 2.3))) for t in (0, 0.25, 0.45, 0.6, 0.72, 0.82, 0.9, 0.95, 0.985, 1.0)]
        for (y0, r0), (y1, r1) in zip(prof[:-1], prof[1:]):                         # Nase (Ogive)
            R.frustum(0, 0, y0, r0, y1, r1, U_TILE, N, cap_top=(y1 >= NOSE_Y + NOSE_H - 0.01))
        for side in (-1, 1):
            flap(R, 256, 276, 5, 3, 7, side)                                          # vordere Klappen (klein)
def flap(R, y0, y1, w0, w1, out, side):
    """Klappe an der Seite (side = +1/-1 entlang x): Trapez, leicht schraeg"""
    x = side * RAD
    p = [R.P((x, y0, -w0)), R.P((x + side * out, y0 + 3, -w0 * 0.7)), R.P((x + side * out, y1 - 2, -w1 * 0.7)), R.P((x, y1, -w1))]
    q = [R.P((x, y0, w0)), R.P((x + side * out, y0 + 3, w0 * 0.7)), R.P((x + side * out, y1 - 2, w1 * 0.7)), R.P((x, y1, w1))]
    uv = [(U_DARK[0], U_DARK[3]), (U_DARK[1], U_DARK[3]), (U_DARK[1], U_DARK[2]), (U_DARK[0], U_DARK[2])]
    R.face([p[0], p[1], q[1], q[0]], uv, twosided=True)
    R.face([p[1], p[2], q[2], q[1]], uv, twosided=True)
    R.face([p[2], p[3], q[3], q[2]], uv, twosided=True)
R = Mesh(); build_rocket(R)
nr = R.write(os.path.join("effects", "modrocket.pie"))
# (Wunsch 22:13) Ankunft im Orbit: Boosterstufe bricht weg und faellt, die Spitze oeffnet sich -> Einzelteile fuer die Engine (modrocket)
Bm = Mesh(); build_rocket(Bm, ship=False, nose=False); Bm.write(os.path.join("effects", "modrocket_booster.pie"))
Sm = Mesh(); build_rocket(Sm, booster=False, nose=False); Sm.write(os.path.join("effects", "modrocket_ship.pie"))
for side, nm in ((-1, "modrocket_nosel.pie"), (1, "modrocket_noser.pie")):
    Nm = Mesh()
    prof = [(NOSE_Y + NOSE_H * t, RAD * math.sqrt(max(0.0, 1 - t ** 2.3))) for t in (0, 0.25, 0.45, 0.6, 0.72, 0.82, 0.9, 0.95, 0.985, 1.0)]
    HN = N // 2
    a0 = -math.pi / 2 if side > 0 else math.pi / 2                       # Halbschale auf der eigenen x-Seite
    u0, u1, v0, v1 = U_TILE
    for (y0, r0), (y1, r1) in zip(prof[:-1], prof[1:]):
        lo = [Nm.P((r0 * math.cos(a0 + math.pi * k / HN), y0, r0 * math.sin(a0 + math.pi * k / HN))) for k in range(HN + 1)]
        hi = [Nm.P((r1 * math.cos(a0 + math.pi * k / HN), y1, r1 * math.sin(a0 + math.pi * k / HN))) for k in range(HN + 1)]
        for k in range(HN):
            ang = a0 + math.pi * (k + 0.5) / HN
            Nm.face([lo[k], lo[k + 1], hi[k + 1], hi[k]], [(u0 + (u1 - u0) * k / HN, v1), (u0 + (u1 - u0) * (k + 1) / HN, v1), (u0 + (u1 - u0) * (k + 1) / HN, v0), (u0 + (u1 - u0) * k / HN, v0)],
                    outward=np.array((math.cos(ang), 0.3, math.sin(ang))), twosided=True)
    flap(Nm, 256, 276, 5, 3, 7, side)
    Nm.pts = [(x - side * RAD, y - NOSE_Y, z) for x, y, z in Nm.pts]                                   # Ursprung = Scharnier (aussen am Ansatz)
    Nm.write(os.path.join("effects", nm))

# ---------------------------------------------------------------- Silo (Bauwerk): (21:09) "das Silo ist das Nexus-Silo, wo sie dann hervorsteigt"
# -> Original-Modell blmssilo.pie (Nexus Missile Silo aus Kampagne 3), unveraendert
import shutil
shutil.copyfile("/tmp/claude-0/cmp/base/structs/blmssilo.pie", os.path.join(OUT, "structs", "modrocketsilo.pie"))
ns = "(Nexus-Silo blmssilo.pie)"

# ---------------------------------------------------------------- Bauwerk + Forschung
sp = os.path.join(ST, "structure.json"); Sx = json.load(open(sp, encoding="utf-8"))
s = copy.deepcopy(Sx["A0PowerPole"])
s.update({"id": "A0RocketSilo", "name": "Rocket Silo", "type": "GENERIC", "structureModel": ["modrocketsilo.pie"], "width": 1, "breadth": 1,
          "height": 3, "hitpoints": 1500, "buildPoints": 1600, "buildPower": 400, "armour": 10, "thermal": 8, "strength": "HARD", "requiresPower": True})
for k in ("incomeProvide", "storageProvide"):
    s.pop(k, None)
Sx["A0RocketSilo"] = s
json.dump(Sx, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); Rr = json.load(open(rp, encoding="utf-8"))
pre = "R-Sys-Engineering01" if "R-Sys-Engineering01" in Rr else "R-Sys-Spade1Mk1"
Rr["R-Sys-RocketSilo"] = {"iconID": "IMAGE_RES_SYSTEMTECH", "id": "R-Sys-RocketSilo", "name": "Rocket Silo", "requiredResearch": [pre],
                          "researchPoints": 2400, "researchPower": 200, "resultStructures": ["A0RocketSilo"], "statID": "A0RocketSilo"}
json.dump(Rr, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Raketensilo: structs/modrocketsilo.pie %s, effects/modrocket.pie %s (Punkte, Dreiecke), Bauwerk A0RocketSilo, Forschung R-Sys-RocketSilo nach %s" % (ns, nr, pre))
