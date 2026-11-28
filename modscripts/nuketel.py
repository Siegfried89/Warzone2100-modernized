"""nuketel.py OUT - (Wunsch 18.11. 00:56) mobile Variante des Atomraketen-Silos: "ein ueberlanger Python-Rumpf mit achtfachen Raedern wie die
russischen Atomraketen-Fahrzeuge mit der grossen Rakete drauf (die Rakete darf kleiner sein)".
- Rumpf Body-NukeTEL: Python-Rumpf 2,6-fach verlaengert (components/bodies/modtelbody.pie); auf Raedern 8 Achsen je Seite (modtelwheels.pie)
- Waffe NukeTEL: die Atomrakete (0,45-fach) liegt auf dem Rumpf (modtelmissile.pie, Drehpunkt hinten) und richtet sich vor dem Schuss wie
  ein Geschuetz auf; Flugbild effects/modnukemissile_s.pie; Einschlag mit Atompilz (Engine modicbm). Reichweite 50 Felder (19.11. 20:38, vorher 35), 6 Minuten Nachladen.
- Vorlage "Nuclear Missile Carrier"; Forschung R-Sys-NukeTEL nach R-Sys-NukeSilo.
NACH nukemissile.py und nukesilo.py."""
import sys, os, json, copy, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
CB = os.path.join(OUT, "components", "bodies"); CW = os.path.join(OUT, "components", "weapons"); CP = os.path.join(OUT, "components", "prop")
EF = os.path.join(OUT, "effects")
for d in (CB, CW, CP, EF):
    os.makedirs(d, exist_ok=True)


def load(path):
    """PIE 2/3 (nur Dreiecke) -> Punkte, Dreiecke (Index + normierte UV), Textur, TYPE, Polygon-Flags"""
    t = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    pts, pol, dims, page, typ = [], [], (1.0, 1.0), None, 0x200
    i = 0
    for line in t:
        w = line.split()
        if w and w[0] == "TEXTURE":
            page = w[2]
            if len(w) >= 5 and float(w[3]) > 0:
                dims = (float(w[3]), float(w[4]))
        if w and w[0] == "TYPE":
            typ = int(w[1], 16)
    while i < len(t):
        w = t[i].split()
        if w and w[0] == "POINTS":
            n = int(w[1]); pts = [[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)]; i += n
        elif w and w[0] == "POLYGONS":
            n = int(w[1])
            for k in range(n):
                q = t[i + 1 + k].split(); flags = int(q[0], 16); c = int(q[1])
                idx = [int(v) for v in q[2:2 + c]]
                off = 2 + c + (4 if flags & 0x4000 else 0)
                uv = [float(v) for v in q[off:off + 2 * c]]
                uvs = [(uv[2 * j] / dims[0], uv[2 * j + 1] / dims[1]) for j in range(c)]
                for j in range(1, c - 1):
                    pol.append((idx[0], idx[j], idx[j + 1], uvs[0], uvs[j], uvs[j + 1]))
            i += n
        if w and w[0] == "LEVEL" and len(w) > 1 and w[1] != "1":
            break
        i += 1
    return np.array(pts, float), pol, page, typ


def write(path, pts, pol, page, typ, conns, extra_tex=""):
    out = ["PIE 3", "TYPE %x" % typ, "TEXTURE 0 %s 0 0" % page]
    if extra_tex:
        out.append(extra_tex)
    out += ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    out += ["\t%.3f %.3f %.3f" % tuple(p) for p in pts]
    out.append("POLYGONS %d" % len(pol))
    for a, b, c, ua, ub, uc in pol:
        out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    if conns:
        out.append("CONNECTORS %d" % len(conns))
        out += ["\t%d %d %d" % tuple(int(round(v)) for v in c) for c in conns]   # Datei: x z(Tiefe) y(Hoehe); ganze Zahlen (die Engine liest keine Exponentenschreibweise)
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")


def find(name, dirs):
    for d in dirs:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    for d in dirs:
        if os.path.isdir(d):
            for f in os.listdir(d):
                if f.lower() == name.lower():
                    return os.path.join(d, f)
    sys.exit("FEHLT " + name)


def components(pts, pol):
    par = list(range(len(pts)))
    def f(x):
        while par[x] != x:
            par[x] = par[par[x]]; x = par[x]
        return x
    for (a, b, c, *_r) in pol:
        par[f(b)] = f(a); par[f(c)] = f(a)
    g = {}
    for k, (a, *_r) in enumerate(pol):
        g.setdefault(f(a), []).append(k)
    return list(g.values())


def subset(pts, pol, keep):
    used = sorted({v for k in keep for v in pol[k][:3]}); mp = {o: n for n, o in enumerate(used)}
    return pts[used], [(mp[pol[k][0]], mp[pol[k][1]], mp[pol[k][2]], pol[k][3], pol[k][4], pol[k][5]) for k in keep]


W_ = os.path.dirname(os.path.abspath(__file__))
SRC_DIRS = lambda sub: [os.path.join(OUT, "components", sub), os.path.join(W_, "out_u", "components", sub)]

# ---------------------------------------------------------------- Hilfen: Quader/Zylinder mit Texturflaechen
class Mesh:
    def __init__(self):
        self.p = []; self.t = []
    def v(self, x, y, z):
        self.p.append((float(x), float(y), float(z))); return len(self.p) - 1
    def quad(self, a, b, c, d, uv, centre):
        """Viereck a-b-c-d (gegen den Uhrzeiger von aussen), uv = 4 Texturpunkte; Ausrichtung nach aussen ueber centre"""
        ids = [self.v(*q) for q in (a, b, c, d)]
        A, B, C = (np.array(q, float) for q in (a, b, c))
        n = np.cross(B - A, C - A)
        flip = n @ ((A + B + C) / 3.0 - np.array(centre, float)) < 0
        tris = [(0, 1, 2), (0, 2, 3)]
        for (x, y, z) in tris:
            if flip:
                y, z = z, y
            self.t.append((ids[x], ids[y], ids[z], uv[x], uv[y], uv[z]))
    def box(self, x0, x1, y0, y1, z0, z1, faces, slope_front=0.0):
        """faces: dict front/back/side/top -> Rechteck (u0,v0,u1,v1) normiert; slope_front: Oberkante vorn um so viel nach hinten (Scheibe schraeg)"""
        c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
        zt0 = z0 + slope_front
        def uv(r):
            u0, v0, u1, v1 = r
            return [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        self.quad((x0, y0, z0), (x1, y0, z0), (x1, y1, zt0), (x0, y1, zt0), uv(faces["front"]), c)        # vorn (-z)
        self.quad((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1), uv(faces["back"]), c)          # hinten
        self.quad((x0, y0, z1), (x0, y0, z0), (x0, y1, zt0), (x0, y1, z1), uv(faces["side"]), c)         # links
        self.quad((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, zt0), uv(faces["side"]), c)         # rechts
        self.quad((x0, y1, zt0), (x1, y1, zt0), (x1, y1, z1), (x0, y1, z1), uv(faces["top"]), c)         # oben
    def wheel(self, cx, cy, cz, r, w, hub, tread, n=20):
        """Rad mit Achse entlang x: Lauffläche (tread-Rechteck) und Radscheiben (hub = Mittelpunkt + Radius in der Textur)"""
        (hu, hv, hr), (t0u, t0v, t1u, t1v) = hub, tread
        c = (cx, cy, cz)
        for side in (-1.0, 1.0):
            xs = cx + side * w / 2.0
            ctr = self.v(xs, cy, cz)
            ring = []
            for k in range(n):
                a = 2 * math.pi * k / n
                ring.append(self.v(xs, cy + r * math.sin(a), cz + r * math.cos(a)))
            for k in range(n):
                a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
                uvc = (hu, hv); uv0 = (hu + hr * math.cos(a0), hv - hr * math.sin(a0)); uv1 = (hu + hr * math.cos(a1), hv - hr * math.sin(a1))
                A = np.array(self.p[ctr]); B = np.array(self.p[ring[k]]); C = np.array(self.p[ring[(k + 1) % n]])
                if np.cross(B - A, C - A)[0] * side < 0:
                    self.t.append((ctr, ring[(k + 1) % n], ring[k], uvc, uv1, uv0))
                else:
                    self.t.append((ctr, ring[k], ring[(k + 1) % n], uvc, uv0, uv1))
        for k in range(n):
            a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p00 = (cx - w / 2, cy + r * math.sin(a0), cz + r * math.cos(a0)); p01 = (cx + w / 2, cy + r * math.sin(a0), cz + r * math.cos(a0))
            p11 = (cx + w / 2, cy + r * math.sin(a1), cz + r * math.cos(a1)); p10 = (cx - w / 2, cy + r * math.sin(a1), cz + r * math.cos(a1))
            vv0 = t0v + (t1v - t0v) * k / n; vv1 = t0v + (t1v - t0v) * (k + 1) / n
            self.quad(p00, p01, p11, p10, [(t0u, vv0), (t1u, vv0), (t1u, vv1), (t0u, vv1)], c)
    def merge(self, pts, pol):
        base = len(self.p)
        self.p.extend([tuple(map(float, q)) for q in pts])
        self.t.extend([(a + base, b + base, c + base, ua, ub, uc) for (a, b, c, ua, ub, uc) in pol])
    def arrays(self):
        return np.array(self.p, float), self.t


def px(x0, y0, x1, y1, size=1024.0):
    return ((x0 + 1) / size, (y0 + 1) / size, (x1 - 1) / size, (y1 - 1) / size)


# ---------------------------------------------------------------- Rumpf: Python, verlaengert + Fuehrerhaus + vordere Raketenstuetze (alles Python-Textur)
# (Wunsch 02:45/02:49) "Da fehlt das Fuehrerhaus wie bei den russischen Raketenfahrzeugen ... aber nicht mit Scav-Textur, eher die
# Python-Textur" und "die Rakete braucht eine Stuetze"
LEN = 3.4
bp, bpol, bpage, btyp = load(find("drhbod11.pie", SRC_DIRS("bodies")))
bp = bp * np.array([1.5, 1.0, LEN])      # (Wunsch 19.11. 20:38 "das Fahrzeug etwas breiter machen"): 1,15 -> 1,5 (halbe Breite 11,5 -> 15)
zmin, zmax = bp[:, 2].min(), bp[:, 2].max()
top = bp[:, 1].max()
half_w = abs(bp[:, 0]).max()
PIVOT_Z = zmax - 14.0                      # Drehpunkt der Rakete (hinten)
# (Wunsch 18.11. 11:42 "nimm lieber doch diese Version ohne die vielen Streifen. Die war besser. Die Groesse war auch besser")
# -> wieder Stand v3: Python-Textur page-14 direkt, keine Warnstreifen, kleineres Fuehrerhaus. (Streifen-Fassung: nuketel_v4_streifen.py)
# (11:54 "vorn die Stossstange: nein, die neuere war deutlich besser") -> nur die gelb-schwarz gestreifte Stossstange aus v4 bleibt.
# Eigene Seite page-1348-tel.png = Python-Textur (page-14) + Streifenfeld; Teamfarben-Maske von page-14 uebernommen (Streifen ohne Teamfarbe)
from PIL import Image as _Img
TEL_PAGE = "page-1348-tel.png"
_src14 = None
for _d in (os.path.join(OUT, "texpages"), os.path.join(W_, "tex", "texpages"), "/tmp/claude-0/cmp/base/texpages"):
    if os.path.exists(os.path.join(_d, "page-14-droid-hubs.png")):
        _src14 = _d; break
_tex = np.asarray(_Img.open(os.path.join(_src14, "page-14-droid-hubs.png")).convert("RGB").resize((1024, 1024), _Img.NEAREST)).astype(np.float32)
_y0, _y1, _x0, _x1 = 452, 500, 164, 476
_yy, _xx = np.mgrid[_y0:_y1, _x0:_x1]
_band = (((_xx + _yy) // 14) % 2 == 0)
_stripe = np.where(_band[..., None], np.array([236, 196, 24], np.float32), np.array([22, 22, 22], np.float32))
_stripe *= (0.92 + 0.16 * np.random.default_rng(1348).random(_stripe.shape[:2]))[..., None]
_tex[_y0:_y1, _x0:_x1] = _stripe
_tex[_y0:_y0 + 2, _x0:_x1] *= 0.5; _tex[_y1 - 2:_y1, _x0:_x1] *= 0.5
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
_Img.fromarray(np.clip(_tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", TEL_PAGE))
for _d in (_src14, "/tmp/claude-0/cmp/base/texpages"):
    _mp = os.path.join(_d, "page-14_tcmask.png")
    if os.path.exists(_mp):
        _m = np.asarray(_Img.open(_mp).convert("L").resize((1024, 1024), _Img.NEAREST)).copy()
        _m[_y0:_y1, _x0:_x1] = 0
        _Img.fromarray(_m, "L").save(os.path.join(OUT, "texpages", "page-1348_tcmask.png"))
        break
P14 = {"panel": px(88, 272, 192, 370), "visor": px(594, 196, 700, 252), "dark": px(484, 248, 594, 292), "plate": px(752, 108, 836, 176),
       "stripe": px(_x0 + 2, _y0 + 3, _x1 - 2, _y1 - 3)}
body = Mesh()
body.merge(bp, bpol)
CAB_L = float(os.environ.get("TEL_CAB_L", "30.0"))     # Fuehrerhaus wie in v3 (vor dem Wunsch "noch groesser")
CAB_H = float(os.environ.get("TEL_CAB_H", "34.0"))
cab_z0, cab_z1 = zmin - CAB_L + 4.0, zmin + 4.0
cw = half_w + 2.5
body.box(-cw, cw, 4.0, CAB_H, cab_z0, cab_z1,
         {"front": P14["visor"], "back": P14["dark"], "side": P14["panel"], "top": P14["plate"]}, slope_front=float(os.environ.get("TEL_SLOPE", "5.0")))
# (12:07 "die vordere Stossstange sollte das Grau sein, das du in einer Version gemacht hattest - nicht das Dunkelgrau der ersten Version
#  und auch kein weiterer Warnstreifen") -> ganz im hellen Silbergrau (wie die Oberkante der Fassung von 11:5x); hinterer Warnstreifen bleibt
GREY = px(960, 10, 1015, 60)
# (12:39 Bildvergleich: "die RECHTE Variante ist die Gute" = Stossstange in der Python-Plattentextur wie die Fuehrerhaus-Seiten)
body.box(-cw, cw, 3.0, 11.0, cab_z0 - 6.0, cab_z0 - 0.5, {"front": P14["panel"], "back": P14["dark"], "side": P14["panel"], "top": P14["panel"]})   # Stossstange
bpts, btri = body.arrays()

# ---------------------------------------------------------------- Rakete (liegend, Drehpunkt hinten) + Stuetzen + Flugbild
mp_, mpol, mpage, mtyp = load(find("modnukemissile.pie", [EF]))
S = 0.55
m = mp_ * S
Lm = m[:, 1].max()
R_ = max(abs(m[:, 0]).max(), abs(m[:, 2]).max())
Rb = 12.0 * S                               # Rumpfradius der Rakete (ohne Flossen)
LIFT = Rb + 3.0                             # Raketenachse ueber dem Drehpunkt (Platz fuer den Tragbalken)
# vordere Stuetze im Rumpf: Bock auf der Ladeflaeche unter dem vorderen Raketendrittel (die Rakete liegt darauf, wenn sie nicht steht)
rest_z = PIVOT_Z - Lm * 0.72
body.box(-3.0, 3.0, top - 0.5, top + LIFT - Rb - 0.2, rest_z - 3.0, rest_z + 3.0, {"front": P14["dark"], "back": P14["dark"], "side": P14["dark"], "top": P14["dark"]})
body.box(-Rb - 1.5, Rb + 1.5, top + LIFT - Rb - 2.0, top + LIFT - Rb - 0.2, rest_z - 3.5, rest_z + 3.5, {"front": P14["dark"], "back": P14["dark"], "side": P14["dark"], "top": P14["dark"]})
# hinterer Lagerbock am Drehpunkt
body.box(-Rb - 1.0, Rb + 1.0, top - 0.5, top + 3.5, PIVOT_Z - 5.0, PIVOT_Z + 5.0, {"front": P14["dark"], "back": P14["dark"], "side": P14["dark"], "top": P14["dark"]})
bpts, btri = body.arrays()
write(os.path.join(CB, "modtelbody.pie"), bpts, btri, TEL_PAGE, btyp, [(0, round(PIVOT_Z, 1), round(top + 3.0, 1))])

# Rakete + Tragbalken (Erector) + Halteschellen - bewegen sich beim Aufrichten mit
lying = np.stack([m[:, 0], m[:, 2] + LIFT, -m[:, 1]], axis=1)
# (18.11. 20:46 "Die mobile Abschussanimation funktioniert gar nicht"): Rakete und Aufrichter getrennt - die Waffe ist der Aufrichter
# (Tragbalken + Schellen, richtet sich zum Start senkrecht auf), die Engine (modicbm) zeichnet die Rakete darauf, solange sie geladen ist
rk = Mesh()
rk.merge(lying, mpol)
rpts, rtri = rk.arrays()
mis = Mesh()
RIB = px(40, 530, 470, 620)                 # graues Heckteil der Raketen-Textur (page-1346)
DARK = px(780, 530, 1010, 620)              # dunkles Band
beam_len = Lm * 0.85
mis.box(-2.5, 2.5, -0.5, LIFT - Rb + 0.5, -beam_len, 4.0, {"front": DARK, "back": DARK, "side": RIB, "top": RIB})
for fz in (0.18, 0.55, 0.80):                # Halteschellen um die Rakete
    zc = -Lm * fz
    mis.box(-Rb - 1.2, Rb + 1.2, LIFT - Rb - 0.8, LIFT + Rb + 1.0, zc - 1.8, zc + 1.8, {"front": DARK, "back": DARK, "side": DARK, "top": DARK})
mpts, mtri = mis.arrays()
spec = "SPECULARMAP 0 page-1346-nuke_sm.png"
write(os.path.join(CW, "modtelmissile.pie"), mpts, mtri, mpage, 0x200, [(0, round(-Lm, 1), round(LIFT, 1))], spec)    # Aufrichter
write(os.path.join(CW, "modtelrocket.pie"), rpts, rtri, mpage, 0x200, [], spec)                                       # Rakete darauf
print("  TEL: Raketenlaenge %.1f, Achse %.1f ueber dem Drehpunkt, Drehpunkt z %.1f, Ladeflaeche %.1f, halbe Breite %.1f" % (Lm, LIFT, PIVOT_Z, top, half_w))
flight = np.stack([m[:, 0], m[:, 2], -(m[:, 1] - Lm / 2.0)], axis=1)
write(os.path.join(EF, "modnukemissile_s.pie"), flight, mpol, mpage, 0x200, [], spec)

# ---------------------------------------------------------------- 8 Achsen: runde, gleich grosse Raeder (Python-Rad-Textur page-16)
# (02:45/02:49) "keine 8 Raeder, sondern 2 zu viel ... gleichmaessiger (gleich gross), etwas groesser ... noch etwas runder"
n_ax = 8
WR, WW = 10.5, 6.5                          # Radius, Breite
HUB = (408 / 1024.0, 665 / 1024.0, 26 / 1024.0)     # Radbild (grau) auf page-16
TREAD = px(381, 645, 386, 686)               # dunkle Reifenflanke als Laufflaeche
wm = Mesh()
z0, z1 = cab_z0 + WR + 1.0, zmax - WR - 1.0
for sgn in (-1.0, 1.0):
    wx = sgn * (half_w + WW / 2.0 + 0.6)
    for k in range(n_ax):
        zk = z0 + (z1 - z0) * k / (n_ax - 1)
        wm.wheel(wx, WR, zk, WR, WW, HUB, TREAD, n=22)
wpts, wtri = wm.arrays()
write(os.path.join(CP, "modtelwheels.pie"), wpts, wtri, "page-16-droid-drives.png", 0x200, [])

# ---------------------------------------------------------------- Werte
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, Wp, T, R = J("body"), J("weapons"), J("templates"), J("research")
b = copy.deepcopy(B["Body11ABT"])
pem = copy.deepcopy(b.get("propulsionExtraModels", {}))
for pid in ("wheeled01", "wheeled02", "wheeled03"):
    pem[pid] = {"left": "modtelwheels.pie"}
b.update({"id": "Body-NukeTEL", "name": "Nuclear Missile Carrier", "model": "modtelbody.pie", "weaponSlots": 1, "hitpoints": 520,
          "buildPoints": 1400, "buildPower": 450, "weight": 6200, "powerOutput": 32000, "designable": 1, "propulsionExtraModels": pem})
B["Body-NukeTEL"] = b
src = Wp.get("Rocket-IDF") or Wp.get("Howitzer150Mk1")
w = copy.deepcopy(src)
w.update({"id": "NukeTEL", "name": "Nuclear Missile (mobile)", "weaponSubClass": "MISSILE", "movement": "INDIRECT", "model": "modtelmissile.pie",
          "flightGfx": "modnukemissile_s.pie", "facePlayer": 0, "longRange": 6400, "minRange": 768, "flightSpeed": 700, "firePause": 3600,
          "numRounds": 1, "reloadTime": 0, "damage": 2400, "minimumDamage": 40, "radius": 768, "radiusDamage": 1800, "periodicalDamage": 180,
          "periodicalDamageRadius": 512, "periodicalDamageTime": 100, "weaponSize": "HEAVY", "designable": 1, "maxElevation": 85, "minElevation": 0,
          "rotate": 0, "buildPower": 600, "buildPoints": 1500, "weight": 1500, "hitpoints": 300, "explosionWav": "lsrexpl.ogg",
          "hitGfx": "FXMelt.PIE", "missGfx": "FXMelt.PIE", "waterGfx": "FXMelt.PIE", "effectSize": 300, "lightWorld": 1})
for k in ("mountModel", "muzzleGfx", "trailGfx"):
    w.pop(k, None)
Wp["NukeTEL"] = w
T["NukeTELWheels"] = {"available": True, "body": "Body-NukeTEL", "id": "NukeTELWheels", "name": "Nuclear Missile Carrier", "propulsion": "wheeled01",
                      "type": "WEAPON", "weapons": ["NukeTEL"]}
pre = [x for x in ("R-Sys-NukeSilo",) if x in R][:1]
R["R-Sys-NukeTEL"] = {"iconID": "IMAGE_RES_WEAPONTECH", "id": "R-Sys-NukeTEL", "name": "Nuclear Missile Carrier", "requiredResearch": pre,
                      "researchPoints": 7000, "researchPower": 700, "resultComponents": ["Body-NukeTEL", "NukeTEL"], "statID": "NukeTEL"}
Wj("body", B); Wj("weapons", Wp); Wj("templates", T); Wj("research", R)
M = os.path.join(OUT, "script", "modsetup.js")
if os.path.exists(M):
    js = open(M, encoding="utf-8").read()
    if "R-Sys-NukeTEL" not in js:
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableResearch(\"R-Sys-NukeTEL\", P); } catch (e) {}   // mobiler Atomraketen-Werfer (18.11.)\n", 1)
        open(M, "w", encoding="utf-8").write(js)
print("Atomraketen-Werfer: Rumpf Body-NukeTEL (Python x%.1f, Fuehrerhaus, %d gleich grosse Achsen), Waffe NukeTEL, Vorlage NukeTELWheels, Forschung R-Sys-NukeTEL" % (LEN, n_ax))
