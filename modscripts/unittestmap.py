"""unittestmap.py [AUSGABE] [PAKET] - Testgelaende fuer den Einheiten-Designer (Wunsch 28.11. 17:34: "in den Unit Designer einen kleinen
Button "Test" - Mini-Testmap integrieren. Wueste (bisschen schoen machen), kleine sanfte Huegel, Deko (aber nur was Sinn macht und nicht
zuviel). Groesse zwischen klein und mittelgross. Die Einheit geht sofort im jetzigen Zustand auf die Testmap zum Ausprobieren. Ein paar
Ziele zum Schiessen, ein paar Gegnervarianten.")

Karte 72x72 (2 Spieler), Arizona:
 - Boden aus reinen Bodenkacheln (heller Sand, gelbe Duenen, rotbrauner Boden an den Huegeln, ein rissiger Trockensee) - die Engine
   blendet weich; eine Erdpiste von West nach Ost mit Abzweig zum Plundererlager.
 - Hoehen: ueberall leichte Bodenwellen, sieben sanfte Huegel am Rand; Startplatz und Schiessbahn fast eben.
 - Deko sparsam: Felsbrocken an den Huegeln, Wuestenbusche, ein paar Baeume am Trockensee, zwei Wracks an der Piste, Huetten und
   Fass-Stapel im Plundererlager, zwei Oelquellen.
 - Westen: Startplatz der Testeinheit. Davor die Schiessbahn mit Zielen in 6/10/15/21 Feldern Abstand (Panzersperren, Mauer,
   unbewaffnete Fahrzeuge, Gebaeude). Osten: Gegnervarianten - Plundererlager (Fahrzeuge, Infanterie, Turm), Cyborg-Trupp,
   Panzerzug (leicht bis schwer), befestigte Stellung (Tuerme, Bunker) mit Fabrik.
Die Engine (modunittest) stellt Einheit, Ziele und Gegner beim Spielstart auf (Aufstellung in modtest/unittest.json, Spieler 1 ohne KI).

Schreibt <AUSGABE>/2c-Testgelaende.wz (+ Vorschau) und, wenn PAKET angegeben, <PAKET>/modtest/unittest.json."""
import os, sys, json, struct, math, zipfile, shutil
import numpy as np
from PIL import Image, ImageDraw

OUTDIR = sys.argv[1] if len(sys.argv) > 1 else "/home/claude/w/maps_out"
PACK = sys.argv[2] if len(sys.argv) > 2 else None
W = H = 72
NAME = "2c-Testgelaende"
LEVEL = "Sk-Testgelaende-T1"
rng = np.random.RandomState(2811)
TTP = "/tmp/claude-0/cmp/base/wrf/cam1/cam1a/ttypes.ttp"
ROT = lambda r: (r & 3) << 12
XF, YF = 0x8000, 0x4000


def vnoise(scale, seed, w=W + 1, h=H + 1):
    r = np.random.RandomState(seed)
    n = max(2, int(max(w, h) / scale) + 3)
    g = r.rand(n, n)
    ys = np.linspace(0, (h - 1) / scale, h) + 0.5; xs = np.linspace(0, (w - 1) / scale, w) + 0.5
    y0 = ys.astype(int); x0 = xs.astype(int); fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    a = g[np.ix_(y0, x0)]; b = g[np.ix_(y0, x0 + 1)]; c = g[np.ix_(y0 + 1, x0)]; d = g[np.ix_(y0 + 1, x0 + 1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def smooth01(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)


yy, xx = np.mgrid[0:H + 1, 0:W + 1].astype(np.float64)
def dist(px, py): return np.hypot(xx - px, yy - py)

# ---------------------------------------------------------------- Orte (Kachelkoordinaten)
P = [(9, 36), (65, 36)]                 # Startplaetze (Spieler 0 = Testeinheit, 1 = Ziele/Gegner)
UNIT = (12, 36)                         # dort erscheint die Testeinheit (Blick nach Osten)
RANGE = (14, 28, 36, 44)                # Schiessbahn x0, y0, x1, y1
SCAV = (47, 13)                         # Plundererlager
CYB = (45, 47)                          # Cyborg-Trupp
TANKS = (52, 59)                        # Panzerzug
FORT = (59, 36)                         # befestigte Stellung
LAKE = (23, 57)                         # Trockensee
HILLS = [(20, 11, 6.5, 22), (35, 60, 6.0, 18), (55, 24, 4.5, 15), (7, 61, 6.0, 20), (63, 63, 5.0, 14), (36, 17, 5.0, 16), (66, 9, 6.0, 20)]

# ---------------------------------------------------------------- Hoehen (0..255; Weltmass x2)
big = vnoise(20, 101) - 0.5
mid = vnoise(8, 102) - 0.5
micro = (vnoise(3.0, 103) - 0.5) + 0.5 * (vnoise(1.6, 104) - 0.5)
h = 60 + 14 * big + 6 * mid + 5 * micro
for (hx, hy, hr, hh) in HILLS:                       # sanfte Kuppen (verwirbelter Rand)
    a = np.arctan2(yy - hy, xx - hx)
    d = dist(hx, hy) / (hr * (1 + 0.15 * np.sin(3 * a + hx)))
    h += 1.3 * hh * np.exp(-1.6 * d * d)
dune_n = vnoise(26, 105)
dune_r = np.abs(vnoise(5, 106) - 0.5) * 2
dune = smooth01((dune_n - 0.55) * 6)
h += dune * 6 * (1 - dune_r)


def level(mask_w, target, keep=0.35):
    """Flaeche (Gewicht 0..1) auf eine Hoehe ziehen, kleine Wellen bleiben"""
    global h
    h = h * (1 - mask_w) + (target + keep * 5 * micro) * mask_w


lvl0 = float(h[P[0][1], P[0][0]])
level(smooth01((9.5 - dist(*P[0])) / 4), lvl0)
rx0, ry0, rx1, ry1 = RANGE
rect = np.minimum(np.minimum(xx - rx0 + 3, rx1 + 3 - xx), np.minimum(yy - ry0 + 3, ry1 + 3 - yy))
level(smooth01(rect / 3) * 0.85, lvl0 + 2, 0.45)
for c in (SCAV, CYB, TANKS, FORT, P[1]):
    level(smooth01((5.5 - dist(*c)) / 2.5) * 0.7, float(h[c[1], c[0]]), 0.5)
dl = dist(*LAKE)
h = np.where(dl < 7, h - 4 * smooth01((7 - dl) / 3), h)
h = np.clip(h, 8, 240)

# ---------------------------------------------------------------- Bodenarten je Eckpunkt
Y_, S_, R_, M_, G_ = range(5)
g = np.full((H + 1, W + 1), S_, dtype=np.int32)
wx_ = (vnoise(8, 131) - 0.5) * 8; wy_ = (vnoise(8, 132) - 0.5) * 8
def warped(scale, seed):
    base = vnoise(scale, seed, W + 21, H + 21)
    ix = np.clip(np.round(xx + 10 + wx_).astype(int), 0, W + 20); iy = np.clip(np.round(yy + 10 + wy_).astype(int), 0, H + 20)
    return base[iy, ix]
hillw = np.zeros_like(h)
for (hx, hy, hr, hh) in HILLS:
    hillw = np.maximum(hillw, np.exp(-1.6 * (dist(hx, hy) / hr) ** 2))
g = np.where(dune > 0.4, Y_, g)
g = np.where(warped(18, 133) > 0.66, Y_, g)
g = np.where((hillw > 0.45) & (warped(5, 134) > 0.35), R_, g)         # Huegel rotbraun, Kuppe gemischt
g = np.where((warped(5, 135) > 0.84) & (hillw < 0.2) & (dune < 0.3), R_, g)     # vereinzelt kleine rote Flecken
lake = dist(LAKE[0] + wx_ * 0.4, LAKE[1] + wy_ * 0.4)
g = np.where(lake < 5.2 + 1.5 * (vnoise(3, 136) - 0.5), M_, g)
# Erdpiste West-Ost (leicht geschwungen) + Abzweig zum Plundererlager
track = []
for x in np.linspace(P[0][0] + 3, P[1][0] - 2, 160):
    env = 0.3 + 0.7 * float(smooth01((x - RANGE[2]) / 4)) - float(smooth01((x - 46) / 6))   # an Schiessbahn und Stellung gerade
    track.append((x, 36 + 2.2 * math.sin((x - 10) / 9.0) * max(0.0, env)))
for t in np.linspace(0, 1, 70):
    x0_, y0_ = 40.0, track[int((40 - (P[0][0] + 3)) / (P[1][0] - 2 - (P[0][0] + 3)) * 159)][1]
    track.append((x0_ + (SCAV[0] - x0_) * t + 2.5 * math.sin(t * math.pi), y0_ + (SCAV[1] + 3 - y0_) * t))
tr = np.array(track)
best = np.full_like(h, 1e9)
for (tx_, ty_) in tr:
    best = np.minimum(best, np.hypot(xx - tx_, yy - ty_))
g = np.where(best < 0.9, M_, g)

# ---------------------------------------------------------------- Kacheln
PURE = {Y_: [9, 11], S_: [12], R_: [44, 48, 53, 54, 74, 76], M_: [5, 6, 7, 8], G_: [23]}
tex = np.zeros((H, W), dtype=np.int32)
corner = np.stack([g[:-1, :-1], g[:-1, 1:], g[1:, :-1], g[1:, 1:]])
for ty in range(H):
    for tx in range(W):
        c = list(corner[:, ty, tx])
        k = max(set(c), key=lambda v: (c.count(v), -v))
        lst = PURE[k]
        tex[ty, tx] = int(lst[rng.randint(len(lst))]) | ROT(rng.randint(4)) | (XF if rng.rand() < 0.5 else 0)

# ---------------------------------------------------------------- Aufstellung (Engine) und belegte Felder
occ = np.zeros((H, W), dtype=bool)
def block(tx, ty, w=1, b=1, m=0):
    occ[max(0, ty - m):ty + b + m, max(0, tx - m):tx + w + m] = True
block(P[0][0] - 6, P[0][1] - 6, 13, 13)                       # Startplatz frei
block(RANGE[0], RANGE[1], RANGE[2] - RANGE[0] + 1, RANGE[3] - RANGE[1] + 1)
for c in (SCAV, CYB, TANKS, FORT, P[1]):
    block(c[0] - 4, c[1] - 4, 9, 9)
for (tx_, ty_) in tr:                                         # Piste frei
    block(int(tx_), int(ty_), 1, 1, 1)

ux, uy = UNIT
L = {
    "unit": {"x": ux, "y": uy, "dir": 90},
    # Schiessbahn: unbewaffnete Ziele in 6/10/15/21 Feldern Abstand von der Testeinheit
    "targets": (
        [{"s": "A0TankTrap", "x": ux + 6, "y": uy + dy} for dy in (-4, -2, 2, 4)]
        + [{"s": "A0HardcreteMk1Wall", "x": ux + 10, "y": uy + dy} for dy in (-1, 0, 1)]
        + [{"s": "A0ResearchFacility", "x": ux + 21, "y": uy - 4}, {"s": "A0PowerGenerator", "x": ux + 21, "y": uy + 3}]
        + [{"s": "A0HardcreteMk1Wall", "x": FORT[0] - 3, "y": FORT[1] + dy} for dy in (-5, -4, -3, 3, 4, 5)]   # Stellung: Mauer mit Durchfahrt
        + [{"s": "A0TankTrap", "x": FORT[0] - 5, "y": FORT[1] + dy} for dy in (-6, 6)]
        + [{"s": "A0LightFactory", "x": P[1][0] - 1, "y": P[1][1] - 1}]
    ),
    "dummies": [{"t": "ConstructorDroid", "x": ux + 15, "y": uy - 3}, {"t": "CobraSpadeTracks", "x": ux + 15, "y": uy},
                {"t": "ConstructorDroid", "x": ux + 15, "y": uy + 3}],
    # Gegnervarianten: je Gruppe ein Lager; stehen dort (bewachen), "Send wave" schickt sie los, Verluste kommen nach einer Weile wieder
    "groups": [
        {"name": "Scavengers", "x": SCAV[0], "y": SCAV[1], "units": ["BarbarianBuggy", "BabaJeep", "BarbarianRKBuggy", "BaBaPeople", "BaBaPeople", "BaBaPunkR"],
         "structs": [{"s": "A0BaBaGunTower", "x": SCAV[0] + 2, "y": SCAV[1] + 2}]},
        {"name": "Cyborgs", "x": CYB[0], "y": CYB[1], "units": ["Cyb-Chain-GROUND", "Cyb-Chain-GROUND", "Cyb-Cannon-GROUND", "Cyb-Gren", "Cyb-Hvy-Mcannon"]},
        {"name": "Tanks", "x": TANKS[0], "y": TANKS[1], "units": ["A-Viper-Wheels-MG", "A-Viper-Wheels-MG", "CobraHMGHalfTrack", "A-Python-Trk-HC"]},
        {"name": "Fortification", "x": FORT[0], "y": FORT[1], "units": ["CobraLtA-Thalftrack"],
         "structs": [{"s": "WallTower01", "x": FORT[0] - 3, "y": FORT[1] - 2}, {"s": "WallTower01", "x": FORT[0] - 3, "y": FORT[1] + 2},
                     {"s": "GuardTower1", "x": FORT[0] - 1, "y": FORT[1] - 4}, {"s": "PillBox1", "x": FORT[0] - 1, "y": FORT[1] + 4}]},
    ],
}

# ---------------------------------------------------------------- Deko (sparsam, wo sie Sinn macht)
feats = []
def free(tx, ty, w=1, b=1, m=0):
    if tx - m < 1 or ty - m < 1 or tx + w + m >= W - 1 or ty + b + m >= H - 1: return False
    return not occ[ty - m:ty + b + m, tx - m:tx + w + m].any()
def put(name, tx, ty, w=1, b=1, m=0, rot=None):
    if not free(tx, ty, w, b, m): return False
    feats.append((name, tx, ty, w, b, int(rng.randint(4) * 90 if rot is None else rot)))
    occ[ty:ty + b, tx:tx + w] = True
    return True
def pick(lst): return lst[rng.randint(len(lst))]
# Felsbrocken an den Huegelflanken
for (hx, hy, hr, hh) in HILLS:
    for k in range(rng.randint(2, 4)):
        a = rng.rand() * 2 * math.pi; r = hr * (0.5 + 0.6 * rng.rand())
        put(pick(["Boulder1", "Boulder2", "Boulder3"]), int(hx + r * math.cos(a)), int(hy + r * math.sin(a)))
    if rng.rand() < 0.6:
        a = rng.rand() * 2 * math.pi
        put(pick(["GiantBoulder1", "GiantBoulder2", "GiantBoulder3"]), int(hx + 0.4 * hr * math.cos(a)), int(hy + 0.4 * hr * math.sin(a)), 2, 2, 1)
put("ColossalBoulder2", HILLS[0][0] - 1, HILLS[0][1] - 1, 3, 3, 1)
# Wuestenbusche verstreut (nicht auf Piste/Platz), ein paar Baeume am Trockensee
n = 0
while n < 16:
    tx, ty = rng.randint(2, W - 2), rng.randint(2, H - 2)
    if put(pick(["arizonabush1", "arizonabush2", "arizonabush3", "arizonabush4"]), tx, ty, m=1): n += 1
for k in range(5):
    a = rng.rand() * 2 * math.pi; r = 5.5 + 1.5 * rng.rand()
    put(pick(["arizonatree1", "arizonatree2", "arizonatree4", "arizonatree5"]), int(LAKE[0] + r * math.cos(a)), int(LAKE[1] + r * math.sin(a)), m=1)
put("arizonabush2", LAKE[0] + 1, LAKE[1] - 1)
# Wracks an der Piste, Plundererlager: Huetten und Fass-Stapel
occ_save = occ.copy()
occ[:] = False
put("WreckedSuzukiJeep", 40, 39); put("ModWreckM1", 30, 46)
put("BarbHUT", SCAV[0] - 3, SCAV[1] - 2); put("BarbHUT", SCAV[0] + 3, SCAV[1] - 3); put("OilDrum5", SCAV[0] - 3, SCAV[1] + 2)
put("OilDrum10", SCAV[0] + 1, SCAV[1] - 3)
occ |= occ_save
# Oelquellen (eine je Start - auch ein reiner Bau-Entwurf bleibt "im Spiel")
oils = [(P[0][0] - 3, P[0][1] + 4), (P[1][0] + 2, P[1][1] + 4)]

# ---------------------------------------------------------------- Dateien
os.makedirs(OUTDIR, exist_ok=True)
D = os.path.join(OUTDIR, "testgelaende"); shutil.rmtree(D, ignore_errors=True)
MAPDIR = os.path.join(D, "multiplay", "maps", NAME)
os.makedirs(MAPDIR, exist_ok=True)
hb = np.clip(np.round(h[:H, :W]), 0, 255).astype(int)
with open(os.path.join(MAPDIR, "game.map"), "wb") as f:
    f.write(b"map " + struct.pack("<III", 10, W, H))
    for y in range(H):
        for x in range(W):
            f.write(struct.pack("<HB", int(tex[y, x]) & 0xFFFF, int(hb[y, x])))
    f.write(struct.pack("<II", 1, 0))
shutil.copy(TTP, os.path.join(MAPDIR, "ttypes.ttp"))
fj = {}
for i, (nm, tx, ty, w, b, rot) in enumerate(feats):
    fj["feature_%04d" % (i + 1)] = {"name": nm, "position": [int((tx + w / 2.0) * 128), int((ty + b / 2.0) * 128), 0], "rotation": [rot, 0, 0]}
n0 = len(fj)
for j, (tx, ty) in enumerate(oils):
    fj["feature_%04d" % (n0 + j + 1)] = {"name": "OilResource", "position": [tx * 128 + 64, ty * 128 + 64, 0], "rotation": [0, 0, 0]}
json.dump(fj, open(os.path.join(MAPDIR, "feature.json"), "w"), indent=1)
json.dump({}, open(os.path.join(MAPDIR, "struct.json"), "w"))
# je Spieler ein Lastwagen: legt den Startplatz fest (die Engine nimmt ihn beim Aufstellen wieder weg)
dj = {}
for p_, (px, py) in enumerate(P):
    dj["droid_%04d" % (p_ + 1)] = {"id": p_ + 1, "position": [px * 128 + 64, py * 128 + 64, 0], "rotation": [0, 0, 0], "startpos": p_, "template": "ConstructorDroid"}
json.dump(dj, open(os.path.join(MAPDIR, "droid.json"), "w"), indent=1)
with open(os.path.join(D, "multiplay", "maps", NAME + ".gam"), "wb") as f:
    f.write(b"game" + struct.pack("<II", 8, 0) + struct.pack("<I", 2) + struct.pack("<IIII", 0, 0, W, H) + b"\0" * 20)
open(os.path.join(D, LEVEL + ".addon.lev"), "w", newline="\r\n").write(
    '// Testgelaende (Mod): kleine Wuestenkarte fuer den Test-Knopf im Einheiten-Designer\nlevel   %s\nplayers 2\ntype    14\n'
    'dataset MULTI_CAM_1\ngame    "multiplay/maps/%s.gam"\n' % (LEVEL, NAME))
zp = os.path.join(OUTDIR, NAME + ".wz")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
    for root, _d, files in os.walk(D):
        for fn in sorted(files):
            p = os.path.join(root, fn); z.write(p, os.path.relpath(p, D))
print("Karte %s %dx%d: Deko %d, Oel %d, Hoehe %d..%d -> %s (%d KB)" % (NAME, W, H, len(feats), len(oils), hb.min(), hb.max(), zp, os.path.getsize(zp) // 1024))

# ---------------------------------------------------------------- Herausforderung + Aufstellung (im Mod-Paket)
C = {
    "challenge": {
        "name": "Unit test range", "description": "Test range of the unit designer (Test button)",
        "difficulty": "Easy", "map": LEVEL, "maxPlayers": 2, "bases": 0, "powerLevel": 2, "scavengers": 0, "techLevel": 1, "version": 2,
    },
    "locked": {"position": True},
    "player_0": {"team": 0, "position": 0},
    # Spieler 1 ohne KI: eigener Name, der keiner bekannten KI entspricht -> das Spiel laedt kein Skript (Ziele/Gegner bewegt die Engine)
    "player_1": {"ai": "modtest-none", "team": 1, "position": 1, "name": "Test range"},
    "modtest": L,
}
if PACK:
    # (28.11. 23:13 "Es soll OHNE Umschweife direkt in die Map gehen"): die Karte liegt zusaetzlich im Mod-Paket (addon.lev + multiplay/maps),
    # dann findet die Engine sie immer - unabhaengig vom Benutzerordner und davon, welches Menue vorher offen war
    for root, _d, files in os.walk(D):
        for fn in files:
            src = os.path.join(root, fn); dst = os.path.join(PACK, os.path.relpath(src, D))
            os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copy(src, dst)
    os.makedirs(os.path.join(PACK, "modtest"), exist_ok=True)
    json.dump(C, open(os.path.join(PACK, "modtest", "unittest.json"), "w", encoding="utf-8"), indent="\t")
    print("Aufstellung: %s/modtest/unittest.json (%d Ziele, %d Attrappen, %d Gruppen)" % (PACK, len(L["targets"]), len(L["dummies"]), len(L["groups"])))

# ---------------------------------------------------------------- Vorschau
TD = "/home/claude/w/tex/texpages/tertilesc1hw-128/"
GCOL = {Y_: (196, 160, 92), S_: (186, 160, 116), R_: (150, 98, 72), M_: (120, 82, 60), G_: (90, 104, 56)}
SC = 12
gc = np.array([[GCOL[int(v)] for v in row] for row in g[:H, :W]], dtype=np.uint8)
prev = Image.fromarray(gc).resize((W * SC, H * SC), Image.BILINEAR).convert("RGB")
ls = np.zeros((H, W))
for ty in range(H):
    for tx in range(W):
        ls[ty, tx] = (h[ty, tx] - h[ty + 1, tx + 1]) * 0.05
shade = Image.fromarray(np.clip(128 + 128 * ls, 0, 255).astype(np.uint8)).resize((W * SC, H * SC), Image.BILINEAR)
px = np.asarray(prev).astype(np.float32); sh = (np.asarray(shade).astype(np.float32) / 128.0)[..., None]
px = np.clip(px * (0.55 + 0.45 * sh), 0, 255)
prev = Image.fromarray(px.astype(np.uint8))
dr = ImageDraw.Draw(prev)
for (nm, tx, ty, w, b, rot) in feats:
    col = (60, 120, 50) if ("tree" in nm or "bush" in nm) else ((95, 90, 85) if "oulder" in nm else (230, 230, 230))
    dr.rectangle((tx * SC + 2, ty * SC + 2, (tx + w) * SC - 3, (ty + b) * SC - 3), outline=(20, 20, 20), fill=col)
for (tx, ty) in oils:
    dr.ellipse((tx * SC + 2, ty * SC + 2, tx * SC + SC - 2, ty * SC + SC - 2), fill=(10, 10, 10), outline=(255, 200, 0))
for t in L["targets"]:
    dr.rectangle((t["x"] * SC + 1, t["y"] * SC + 1, t["x"] * SC + SC - 1, t["y"] * SC + SC - 1), outline=(255, 80, 80), width=2)
for t in L["dummies"]:
    dr.ellipse((t["x"] * SC + 2, t["y"] * SC + 2, t["x"] * SC + SC - 2, t["y"] * SC + SC - 2), outline=(255, 160, 60), width=2)
for gr in L["groups"]:
    dr.ellipse(((gr["x"] - 3) * SC, (gr["y"] - 3) * SC, (gr["x"] + 3) * SC, (gr["y"] + 3) * SC), outline=(255, 60, 60), width=2)
    dr.text((gr["x"] * SC - 20, (gr["y"] - 4) * SC), gr["name"], fill=(255, 255, 255))
    for s in gr.get("structs", []):
        dr.rectangle((s["x"] * SC, s["y"] * SC, s["x"] * SC + SC, s["y"] * SC + SC), fill=(200, 40, 40))
dr.ellipse((ux * SC - 8, uy * SC - 8, ux * SC + 8, uy * SC + 8), fill=(60, 200, 255))
dr.text((ux * SC - 10, uy * SC + 10), "Test unit", fill=(255, 255, 255))
out = os.path.join(OUTDIR, "testgelaende_vorschau.png")
prev.save(out)
print("Vorschau:", out)
