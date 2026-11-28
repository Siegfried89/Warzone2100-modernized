"""ams.py OUT - (Wunsch 23.11. 03:05) AMS-Tuerme (Raketenabwehr), Treffer-Funken, leuchtende Tracer.
 - "Aus dem Zylinder, an dem die Vindicator-SAM-Waffen befestigt sind, einen AMS-Systemturm machen: im Prinzip nur der Zylinder mit
   einer Waffe, die herausguckt - die Assault Gun (Assault Gun Tower 87), aber ohne die eigene Waffenkuppel, stattdessen der Zylinder."
   -> Turm-Sockel ams_cyl.pie = Trhmslsa (Zylinder der Vindicator-Stellung) ohne die Zielscheibe vorn, Waffe ams_gun.pie = GNMMG2
   (Laeufe der Assault Gun ohne die Kuppel TRMMG), steckt vorn auf halber Hoehe heraus.
 - "Eine Laser-Version aus dem Zylinder (mit einer Kuppel als Haube, sodass eine Art Muelleimerform entsteht)"
   -> ams_lascyl.pie = derselbe Zylinder mit flacher Kuppel (aus dem Achteck des Deckels, Deckel-Textur), Waffe ams_laser.pie = Lauf
   des Puls-Lasers (GNMLAS).
 - "Beide Varianten sollen eine graue Textur bekommen (aehnlich hell wie die Bunker-Buster-Textur)" -> eigene Seite page-1413-amsgrey
   (graue, aufgehellte Fassung von page-17-droid-weapons: mittlere Helligkeit des Zylinders 63 -> wie der Bunker Buster ~100+).
 - "Diese AMS sollen feindliche Raketenartilleriegeschosse noch im Flug zerstoeren koennen, haben aber nur normale AA-Reichweiten."
   -> Waffen AMS-AssaultGun / AMS-Laser (Werte wie Whirlwind / Stormbringer, Reichweite der AA-Waffen, schiessen auch auf VTOLs) mit
   den Engine-Schluesseln "ams" (Raketenabwehr), "amsReload" (ms je Abwehrschuss), "amsChance" (%), "amsTracer" (Leuchtspur-Modell).
   Fuer alle Spieler ab Spielbeginn baubar.
 - "AMS-Systeme ... und in Zukunft alle AA-Systeme sollen Tracer bekommen, die leuchten" -> Regel: jede Flugabwehr-Waffe (AirOnly, ausser
   Raketen/Lenkflugkoerper - die leuchten schon) und jede AMS-Waffe fliegt mit modaatracer.pie (additiv = leuchtet, wirft Licht).
 - Treffer-Funken (Engine GRAVITON_TYPE_SPARK): effects/modspark.pie (kleiner leuchtender Funke, drei gekreuzte Flaechen).
Texturseite page-1414-modglow.png: Funke (links), gelb-orange Leuchtspur (Mitte), rote Laser-Spur (rechts).
NACH allen Waffen-Skripten und arty.py (Regel gilt fuer alle AA-Waffen), VOR kanon.py/clean.py/ktx2pack.py.   ams.py OUT"""
import sys, os, json, copy
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); CW = os.path.join(OUT, "components", "weapons"); EF = os.path.join(OUT, "effects")
TP = os.path.join(OUT, "texpages")
BASE = "/tmp/claude-0/cmp/base"
for d in (CW, EF, TP): os.makedirs(d, exist_ok=True)


def find(sub, name):
    for b in (OUT, BASE):
        d = os.path.join(b, sub)
        if not os.path.isdir(d): continue
        for f in os.listdir(d):
            if f.lower() == name.lower(): return os.path.join(d, f)
    raise SystemExit("ams.py: fehlt " + sub + "/" + name)


def load(path):
    """-> (version, Kopfzeilen ohne LEVELS, Punkte, Polygone [(flags, idx[], uv[] normiert)], Anschluesse)"""
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = int(L[0].split()[1]); tw = th = 256.0
    head = []
    for l in L:
        t = l.split()
        if not t: continue
        if t[0] == "TEXTURE":
            if len(t) >= 5 and float(t[3]) > 0: tw, th = float(t[3]), float(t[4])
        if t[0] in ("NORMALMAP", "SPECULARMAP"): head.append(l.strip())
        if t[0] == "LEVEL": break
    i = next(k for k, l in enumerate(L) if l.startswith("POINTS"))
    n = int(L[i].split()[1])
    P = np.array([[float(v) for v in L[i + 1 + k].split()[:3]] for k in range(n)])
    j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS"))
    pol = []
    for k in range(int(L[j].split()[1])):
        p = L[j + 1 + k].split(); fl = int(p[0], 16); nv = int(p[1]); idx = [int(x) for x in p[2:2 + nv]]; r = p[2 + nv:]
        if fl & 0x4000: r = r[4:]
        uv = [(float(r[2 * q]), float(r[2 * q + 1])) for q in range(nv)]
        if ver == 2: uv = [(u / tw, v / th) for u, v in uv]
        pol.append((idx, uv))
    con = []
    for k, l in enumerate(L):
        if l.startswith("CONNECTORS"):
            con = [tuple(float(x) for x in L[k + 1 + q].split()[:3]) for q in range(int(l.split()[1]))]
            break
    return head, P, pol, con


def write(path, page, head, P, pol, conns=(), typ="200"):
    o = ["PIE 3", "TYPE %s" % typ, "TEXTURE 0 %s 0 0" % page] + list(head) + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    o += ["\t%.4f %.4f %.4f" % tuple(q) for q in P]
    o.append("POLYGONS %d" % len(pol))
    for idx, uv in pol:
        o.append("\t200 %d %s %s" % (len(idx), " ".join(str(i) for i in idx), " ".join("%.6f %.6f" % t for t in uv)))
    if conns:
        o.append("CONNECTORS %d" % len(conns))
        o += ["\t%d %d %d" % tuple(int(round(v)) for v in c) for c in conns]
    open(path, "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")


# ---------------------------------------------------------------- graue Texturseite
src = find("texpages", "page-17-droid-weapons.png")
T = np.asarray(Image.open(src).convert("RGBA")).astype(float)
L = T[..., :3] @ np.array([0.299, 0.587, 0.114])
G = np.clip(L * 1.45 + 48.0, 0, 255)                      # Zylinder 63 -> ~140, schwarze Felder dunkelgrau: hell wie der Bunker Buster
grey = np.dstack([G * 0.98, G, G * 1.02, T[..., 3]])
GREY_PAGE = "page-1413-amsgrey.png"
Image.fromarray(np.clip(grey, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(TP, GREY_PAGE))

# ---------------------------------------------------------------- Zylinder (ohne Zielscheibe vorn)
head, P, pol, _ = load(find("components/weapons", "trhmslsa.pie"))
top_y = P[:, 1].max()
cyl = [k for k in range(len(P)) if abs(P[k, 1] - top_y) < 1e-3 or abs(P[k, 1]) < 1e-3]     # Deckel- und Boden-Achteck
keep = set(cyl)
cpol = [(idx, uv) for idx, uv in pol if all(i in keep for i in idx)]
remap = {old: new for new, old in enumerate(sorted(keep))}
CP = P[sorted(keep)]
# (Wunsch 23.11. 04:23) "Den Zylinder um 90 Grad drehen, dass das dunklere Rechteck bei den Waffen ist - als wuerden sie in den Turm
# hineingehen": die beiden dunklen Seitenflaechen liegen bei +x/-x, die Laeufe zeigen nach -z -> (x, z) -> (z, -x): +x wird vorn (-z).
CP = np.stack([CP[:, 2], CP[:, 1], -CP[:, 0]], 1)
cpol = [([remap[i] for i in idx], uv) for idx, uv in cpol]
H = top_y
R = float(np.mean(np.hypot(CP[:, 0], CP[:, 2])))
# Waffen-Anschluss: Mitte des Zylinders, etwas ueber halber Hoehe (die Laeufe stecken vorn heraus)
GUN_Y = round(H * 0.42)
write(os.path.join(CW, "ams_cyl.pie"), GREY_PAGE, head, CP, cpol, [(0, 0, GUN_Y)])

# ---------------------------------------------------------------- Muelleimer: Zylinder + flache Kuppel
ring_idx = [k for k in range(len(CP)) if abs(CP[k, 1] - H) < 1e-3]
ang = {k: np.arctan2(CP[k, 2], CP[k, 0]) for k in ring_idx}
ring_idx.sort(key=lambda k: ang[k])
top_uv = [uv for idx, uv in cpol if all(abs(CP[i, 1] - H) < 1e-3 for i in idx)]
UVs = np.array([t for uv in top_uv for t in uv]) if top_uv else np.array([[0.1, 0.4], [0.15, 0.45]])
u0, v0 = UVs.min(0); u1, v1 = UVs.max(0)
xs, zs = CP[ring_idx, 0], CP[ring_idx, 2]
def tuv(x, z):
    return (u0 + (x - xs.min()) / max(1e-6, xs.max() - xs.min()) * (u1 - u0), v0 + (z - zs.min()) / max(1e-6, zs.max() - zs.min()) * (v1 - v0))
DH = R * 0.78                                            # Kuppelhoehe (etwas flacher als eine Halbkugel)
DP = [list(q) for q in CP]
dpol = [(idx, uv) for idx, uv in cpol if not all(abs(CP[i, 1] - H) < 1e-3 for i in idx)]   # Deckel faellt weg, Kuppel ersetzt ihn
rings = [ring_idx]
for s, phi in enumerate((np.radians(30), np.radians(58))):
    rr = []
    for k in ring_idx:
        x, z = CP[k, 0] * np.cos(phi), CP[k, 2] * np.cos(phi)
        DP.append([x, H + DH * np.sin(phi), z]); rr.append(len(DP) - 1)
    rings.append(rr)
apex = len(DP); DP.append([0.0, H + DH, 0.0])
DP = np.array(DP)
for a_r, b_r in zip(rings[:-1], rings[1:]):
    n = len(a_r)
    for q in range(n):
        a0, a1, b0, b1 = a_r[q], a_r[(q + 1) % n], b_r[q], b_r[(q + 1) % n]
        for tri in ((a0, b0, a1), (a1, b0, b1)):
            dpol.append((list(tri), [tuv(DP[i, 0], DP[i, 2]) for i in tri]))
n = len(rings[-1])
for q in range(n):
    a0, a1 = rings[-1][q], rings[-1][(q + 1) % n]
    tri = (a0, apex, a1)
    dpol.append((list(tri), [tuv(DP[i, 0], DP[i, 2]) for i in tri]))
# Umlaufsinn der Kuppel nach aussen: Normale zeigt von der Mitte weg (sonst umdrehen) - beide Seiten pruefen
fixed = []
cen = np.array([0.0, H, 0.0])
for idx, uv in dpol:
    if len(idx) == 3 and any(abs(DP[i, 1] - H) > 1e-3 or i in ring_idx for i in idx) and all(DP[i, 1] >= H - 1e-3 for i in idx):
        a, b, c = DP[idx[0]], DP[idx[1]], DP[idx[2]]
        nrm = np.cross(b - a, c - a)
        # Engine: Vorderseite im Uhrzeigersinn (wie die Vanilla-Modelle) - Vergleich mit einer Seitenflaeche des Zylinders
        fixed.append((idx, uv, nrm, (a + b + c) / 3 - cen))
    else:
        fixed.append((idx, uv, None, None))
# Bezug: eine Seitenflaeche des Zylinders (Original-Wicklung)
side = next((idx for idx, uv in cpol if len(set(abs(CP[i, 1] - H) < 1e-3 for i in idx)) == 2), None)
sign = 1.0
if side is not None:
    a, b, c = CP[side[0]], CP[side[1]], CP[side[2]]
    nrm = np.cross(b - a, c - a); out = (a + b + c) / 3; out[1] = 0
    sign = 1.0 if np.dot(nrm, out) > 0 else -1.0
dpol2 = []
for idx, uv, nrm, outv in fixed:
    if nrm is not None and np.dot(nrm, outv) * sign < 0:
        idx = [idx[0], idx[2], idx[1]]; uv = [uv[0], uv[2], uv[1]]
    dpol2.append((idx, uv))
write(os.path.join(CW, "ams_lascyl.pie"), GREY_PAGE, head, DP, dpol2, [(0, 0, GUN_Y)])

# ---------------------------------------------------------------- Waffen (grau)
for srcn, dst in (("gnmmg2.pie", "ams_gun.pie"), ("gnmlas.pie", "ams_laser.pie")):
    h2, P2, pol2, con2 = load(find("components/weapons", srcn))
    write(os.path.join(CW, dst), GREY_PAGE, h2, P2, pol2, con2 or [(0, -P2[:, 2].min(), (P2[:, 1].min() + P2[:, 1].max()) / 2)])

# ---------------------------------------------------------------- Leucht-Texturen und -Modelle
GW, GH = 192, 64
img = np.zeros((GH, GW, 4))
yy, xx = np.mgrid[0:GH, 0:64]
r = np.hypot(xx - 31.5, yy - 31.5) / 31.5
core = np.clip(1 - r / 0.35, 0, 1) ** 1.5; halo = np.clip(1 - r, 0, 1) ** 2.2
img[:, 0:64, :3] = np.array([255, 190, 80]) * halo[..., None] + np.array([0, 65, 175]) * core[..., None]
def streak(rgb_edge, rgb_core):
    yy2, xx2 = np.mgrid[0:GH, 0:64]
    across = np.exp(-((yy2 - 31.5) / 9.0) ** 2); hot = np.exp(-((yy2 - 31.5) / 3.2) ** 2)
    along = np.clip(np.minimum(xx2 / 10.0, (63 - xx2) / 22.0), 0, 1)   # Spitze vorn hell, Schweif laeuft aus
    return np.array(rgb_edge) * (across * along)[..., None] + (np.array(rgb_core) - np.array(rgb_edge)) * (hot * along)[..., None]
img[:, 64:128, :3] = streak([255, 150, 30], [255, 245, 200])
img[:, 128:192, :3] = streak([255, 30, 20], [255, 210, 200])
img[..., 3] = 255
GLOW = "page-1414-modglow.png"
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(TP, GLOW))


def uvbox(x0, x1):   # normierte Texturkoordinaten eines Feldes
    return x0 / GW, x1 / GW


def crossed(path, half_len, half_w, ub, typ="202"):
    """zwei gekreuzte Flaechen laengs z (sichtbar aus allen Richtungen ausser genau von vorn), Spitze bei -z"""
    u0_, u1_ = ub
    P_, pl_ = [], []
    for k, (ax, ay) in enumerate(((1, 0), (0, 1))):
        b = len(P_)
        P_ += [(-half_w * ax, -half_w * ay, -half_len), (half_w * ax, half_w * ay, -half_len), (half_w * ax, half_w * ay, half_len), (-half_w * ax, -half_w * ay, half_len)]
        quv = [(u0_, 0.0), (u0_, 1.0), (u1_, 1.0), (u1_, 0.0)]
        for tri in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
            pl_.append(([b + t for t in tri], [quv[t] for t in tri]))
    write(path, GLOW, [], np.array(P_), pl_, [(0, 0, 0)], typ)


def spark(path, size):
    u0_, u1_ = uvbox(0, 64)
    P_, pl_ = [], []
    for axes in ((0, 1), (1, 2), (0, 2)):
        b = len(P_)
        for (sa, sb) in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            q = [0.0, 0.0, 0.0]; q[axes[0]] = sa * size; q[axes[1]] = sb * size; P_.append(tuple(q))
        quv = [(u0_, 0.0), (u1_, 0.0), (u1_, 1.0), (u0_, 1.0)]
        for tri in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
            pl_.append(([b + t for t in tri], [quv[t] for t in tri]))
    write(path, GLOW, [], np.array(P_), pl_, [(0, 0, 0)], "202")


spark(os.path.join(EF, "modspark.pie"), 1.4)
crossed(os.path.join(EF, "modamstracer.pie"), 7.0, 0.9, uvbox(64, 128))
crossed(os.path.join(EF, "modamstracer_las.pie"), 11.0, 0.8, uvbox(128, 192))
# Leuchtspur fuer normale Flugabwehr-Geschosse: eine Flaeche, die sich zur Kamera dreht (TYPE 212 = zur Kamera rollen + additiv)
u0_, u1_ = uvbox(64, 128)
P_ = np.array([(-1.6, 0, 13), (-1.6, 0, -13), (1.6, 0, -13), (1.6, 0, 13)])
quv = [(u1_, 1.0), (u0_, 1.0), (u0_, 0.0), (u1_, 0.0)]
write(os.path.join(EF, "modaatracer.pie"), GLOW, [], P_, [([3, 2, 1], [quv[3], quv[2], quv[1]]), ([3, 1, 0], [quv[3], quv[1], quv[0]])], [(0, 0, 0)], "212")

# ---------------------------------------------------------------- Werte
W = json.load(open(os.path.join(ST, "weapons.json"), encoding="utf-8"))
def mk(wid, base, name, model, mount, reload_ms, chance, tracer):
    w = copy.deepcopy(W[base])
    w.update({"id": wid, "name": name, "model": model, "mountModel": mount, "designable": 1, "ams": 1, "amsReload": reload_ms,
              "amsChance": chance, "amsTracer": tracer, "flags": "AirOnly"})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll"): w.pop(k, None)
    W[wid] = w
mk("AMS-AssaultGun", "QuadRotAAGun", "AMS Assault Gun", "ams_gun.pie", "ams_cyl.pie", 700, 55, "modamstracer.pie")
mk("AMS-Laser", "AAGunLaser", "AMS Laser", "ams_laser.pie", "ams_lascyl.pie", 1100, 75, "modamstracer_las.pie")
W["AMS-Laser"]["flightGfx"] = "modredlaser.pie" if os.path.exists(os.path.join(EF, "modredlaser.pie")) else W["AMS-Laser"].get("flightGfx")

# leuchtende Tracer fuer alle Flugabwehr-Waffen (auch kuenftige) und die AMS
def flags(v):
    f = v.get("flags") or ""
    return f if isinstance(f, list) else [x.strip() for x in f.split(",")]
n_tr = 0
for k, v in W.items():
    if not isinstance(v, dict): continue
    aa = "AirOnly" in flags(v) or v.get("ams")
    if not aa or v.get("weaponSubClass") in ("ROCKET", "MISSILE", "SLOWROCKET", "SLOWMISSILE", "ENERGY"): continue
    v["flightGfx"] = "modaatracer.pie"; v["lightWorld"] = 1; n_tr += 1
json.dump(W, open(os.path.join(ST, "weapons.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "AMS-AssaultGun" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { makeComponentAvailable("AMS-AssaultGun", P); makeComponentAvailable("AMS-Laser", P); } catch (e) {}   // AMS-Tuerme (23.11. 03:05)\n', 1)
    open(M, "w", encoding="utf-8").write(js)
print("AMS: ams_cyl/ams_lascyl (Zylinder r%.1f h%.1f, Waffen-Anschluss y%d) + ams_gun/ams_laser, Seite %s; Funke modspark.pie; "
      "Leuchtspur fuer %d AA-/AMS-Waffen" % (R, H, GUN_Y, GREY_PAGE, n_tr))
