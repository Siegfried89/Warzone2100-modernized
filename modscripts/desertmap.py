"""Wuestenkarte 'Wueste' (Scav-Karte 3, 2 Spieler, 256x256 Kacheln = groesste Kartengroesse der Engine).
Wunsch 5d: riesige, schoene, detaillierte Wueste (Steine, viel Freiflaeche, ab und zu Huegel, flache Stellen, kleine Siedlungen als Features;
der leere Eindruck ueberwiegt). Die LINKE Haelfte ist die Startzone (kleine Siedlung, Basis von Spieler 0), die RECHTE Haelfte wird im Spielverlauf
freigeschaltet (Missionsskript, setScrollLimits) und ist die Heimat von New Paradigm (Spieler 1).
Aufbau:
  * Dueneneffekt: grosse Rauschfelder fuer die Hoehe, nach Osten staerker; flache Plaetze um Siedlungen und Basen; einzelne Tafelberge (Mesas).
  * Felsgrat zwischen West und Ost (x ~ 126) mit zwei Durchgaengen (Tor Mitte, Pass Sued).
  * Verfallene Fernstrasse (Asphalt, mit Luecken): Basis West -> Tor -> Osten -> Basis New Paradigm.
  * 14 Siedlungen (Betonplatte, Huetten, Ruinen, Wracks, Beute), viel Freiflaeche, Felsen/Riesenfelsen/Buesche sparsam.
  * Oelquellen: Gruppen bei den Siedlungen und Basen.
  * labels.json: Gebiete/Marken fuer das Missionsskript (multiplay/script/rules/mission_wueste.js).
wuestenkarte: desertmap.py [AUSGABEORDNER]   (schreibt <AUSGABE>/2c-Wueste.wz, den Ordner <AUSGABE>/desert/ und wueste_vorschau.png)"""
import os, sys, json, struct, math, zipfile, shutil
import numpy as np
from scipy import ndimage as ndi

OUTDIR = sys.argv[1] if len(sys.argv) > 1 else "desertmap_out"
W = H = 256
rng = np.random.RandomState(2101)
TTP = "/tmp/claude-0/cmp/base/wrf/cam1/cam1a/ttypes.ttp"   # Arizona-Kachel-Typentabelle

# ---- Kachel-Nummern (Arizona, siehe citymap.py)
CONCRETE = (22, 77, 22, 77, 19)
CONCRETE_EDGE = 21
ASPHALT = 59
CROSSING = 57
DUST = (12, 1, 4, 42)
DUST_BRUSH = (0, 9, 10, 11)
RED = (20, 27, 29, 41, 43, 44, 48, 53, 54)
BAKED = (2, 3, 6, 36)
ROT = lambda r: (r & 3) << 12
XF, YF = 0x8000, 0x4000


def vnoise(scale, seed):
    r = np.random.RandomState(seed)
    n = max(2, int(W / scale) + 2)
    g = r.rand(n, n)
    ys = np.linspace(0, n - 2.001, H); xs = np.linspace(0, n - 2.001, W)
    y0 = ys.astype(int); x0 = xs.astype(int); fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    a = g[np.ix_(y0, x0)]; b = g[np.ix_(y0, x0 + 1)]; c = g[np.ix_(y0 + 1, x0)]; d = g[np.ix_(y0 + 1, x0 + 1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


yy, xx = np.mgrid[0:H, 0:W]
dust_n = 0.50 * vnoise(40, 21) + 0.32 * vnoise(14, 22) + 0.18 * vnoise(5, 23)
var_n = vnoise(6, 24)
red_n = vnoise(26, 25)

# ---- Orte (Kachel-Koordinaten)
P0 = (34, 196)                 # Spieler 0 (Scavenger): Siedlung im Suedwesten
P1 = (224, 46)                 # Spieler 1 (New Paradigm): Festung im Nordosten
GATE = (126, 128)              # Tor im Felsgrat
PASS = (126, 214)              # zweiter Durchgang
RIDGE_X = 126
SETTLE = [                     # (x, y, Radius, Art)  Art: 0 Dorf, 1 Ruinenfeld, 2 Tankstelle/Werkstatt, 3 Vorposten
    (34, 196, 12, 0),          # Basis West (Spieler 0)
    (70, 150, 6, 0), (88, 226, 6, 2), (52, 96, 6, 1), (96, 70, 5, 3), (108, 172, 5, 1),
    (126, 128, 8, 3),          # Tor
    (160, 190, 7, 0), (176, 118, 6, 2), (150, 60, 6, 1), (196, 224, 7, 0), (214, 150, 6, 1), (186, 78, 6, 3),
    (224, 46, 15, 3),          # Festung Ost (Spieler 1)
]

# ---- Gelaende-Hoehe (Wert * 2 = Weltmass)
H0 = 150
east = np.clip((xx - 60) / 190.0, 0, 1)                    # nach Osten wilder
amp = 0.55 + 0.9 * east
hgt = H0 + ((vnoise(56, 31) - 0.5) * 64 + (vnoise(22, 32) - 0.5) * 26 + (vnoise(8, 33) - 0.5) * 6) * amp
# Tafelberge (Mesas): flache Kuppen mit steilem Rand
for _ in range(16):
    mx = int(rng.randint(20, 240)); my = int(rng.randint(20, 240)); mr = int(rng.randint(7, 16)); mh = int(rng.randint(26, 52))
    if any(math.hypot(mx - sx, my - sy) < sr + mr + 8 for sx, sy, sr, _k in SETTLE): continue
    d = np.hypot(xx - mx, yy - my) / mr
    hgt += mh * np.exp(-np.power(d, 6)) * 1.0
# Felsgrat zwischen West und Ost (mit Durchgaengen)
rx = RIDGE_X + 2.5 * np.sin(yy / 17.0)
ridge = 46 * np.exp(-np.power((xx - rx) / 4.5, 2))
gap = np.minimum(1.0, np.hypot(yy - GATE[1], 0 * xx) / 11.0)
gap2 = np.minimum(1.0, np.hypot(yy - PASS[1], 0 * xx) / 9.0)
ridge *= np.minimum(gap, gap2) ** 1.5
hgt += ridge
# flache Plaetze (Siedlungen, Basen)
for sx, sy, sr, _k in SETTLE:
    d = np.hypot(xx - sx, yy - sy)
    keep = np.clip((d - sr) / 10.0, 0, 1)
    hgt = H0 + (hgt - H0) * keep + 0.0
hgt = np.clip(hgt, 20, 250).astype(np.int32)

# ---- Fernstrasse: Basis West -> Norden zum Tor -> Osten -> Norden zur Festung
O = np.zeros((H, W), np.int8)          # 1 Asphalt waagrecht, 2 senkrecht, 3 Kreuzung
def hline(y, x0, x1):
    for x in range(min(x0, x1), max(x0, x1) + 1):
        for dy_ in (-1, 0, 1): O[y + dy_, x] = 3 if O[y + dy_, x] == 2 else 1
def vline(x, y0, y1):
    for y in range(min(y0, y1), max(y0, y1) + 1):
        for dx_ in (-1, 0, 1): O[y, x + dx_] = 3 if O[y, x + dx_] == 1 else 2
vline(P0[0], GATE[1], P0[1] - 12)
hline(GATE[1], P0[0] - 1, P1[0] + 1)
vline(P1[0], P1[1] + 15, GATE[1])
# Verfall: Luecken in der Strasse
decay = vnoise(7, 41) > 0.70
O[decay & (O > 0)] = 0
road = O > 0
# Wegbereiche (frei von Objekten): Strasse + 1 Rand
road_near = ndi.binary_dilation(road, iterations=1)

# ---- (Antwort 17.11. 14:24 "Klippenring auch auf der Wueste: ja") - wie auf der Stadtkarte (Wunsch 22): um die Scav-Siedlung im
# Suedwesten ein Klippenring, steile Felswand ZUR Siedlung hin, oben ein Plateau, nach aussen ein sanfter Hang. Durchgaenge an der
# Fernstrasse (Norden) und nach Osten/Suedosten zu den anderen Siedlungen. Auf dem Plateau stehen vereinzelt Belagerungs-Artillerie-
# panzer (Skript cityarty.py, Stellungen in wueste_arty_spots.json), die die Siedlung grossraeumig beschiessen.
RING_C = P0
RING_IN = 24.0; RING_FACE = 1.8; RING_PLAT = 6.0; RING_SLOPE = 12.0; RING_TOP = 236
_dr = np.hypot(xx - RING_C[0], yy - RING_C[1])
_ra = np.clip((_dr - RING_IN) / RING_FACE, 0, 1); _ra = _ra * _ra * (3 - 2 * _ra)
_rb = np.clip((_dr - (RING_IN + RING_FACE + RING_PLAT)) / RING_SLOPE, 0, 1)
_rprof = np.where(_dr < RING_IN + RING_FACE + RING_PLAT, _ra, 0.5 * (1 + np.cos(np.pi * _rb)))
_ang = np.degrees(np.arctan2(yy - RING_C[1], xx - RING_C[0]))
def _angd(a, b): return np.abs((a - b + 180.0) % 360.0 - 180.0)
_gapw = np.ones((H, W))
for _ga, _gw in ((-90.0, 13.0), (-25.0, 11.0), (30.0, 11.0)):          # Strasse nach Norden, Ost-Nordost, Suedost
    _g = np.clip((_angd(_ang, _ga) - _gw * 0.55) / (_gw * 0.6), 0, 1)
    _gapw = np.minimum(_gapw, _g * _g * (3 - 2 * _g))
_gapw = np.minimum(_gapw, np.clip((ndi.distance_transform_edt(~road) - 3) / 5.0, 0, 1))   # auch sonst nie ueber der Strasse
ringw = _rprof * _gapw
_rtop = RING_TOP + (vnoise(9, 77) - 0.5) * 14
hgt = np.round(hgt + (_rtop - hgt) * ringw).astype(np.int32)
hgt = np.clip(hgt, 20, 250).astype(np.int32)

# ---- Siedlungs-/Basis-Masken
plate = np.zeros((H, W), bool); plate_edge = np.zeros((H, W), bool)
for sx, sy, sr, k in SETTLE:
    d = np.hypot(xx - sx, yy - sy) + 1.6 * (vnoise(5, 50 + sx) - 0.5) * 6
    plate |= d <= sr * (0.55 if k != 3 or sr < 10 else 0.7)
    plate_edge |= (d <= sr * (0.55 if k != 3 or sr < 10 else 0.7) + 1.2)
plate_edge &= ~plate
base0 = np.hypot(xx - P0[0], yy - P0[1]) <= 12
base1 = np.hypot(xx - P1[0], yy - P1[1]) <= 15

# ---- Boden-Kacheln
tex = np.zeros((H, W), dtype=np.int32)
for y in range(H):
    for x in range(W):
        n = dust_n[y, x]; v = var_n[y, x]; rd = red_n[y, x]
        r = int(rng.randint(0, 4)); fl = int(rng.randint(0, 4)) << 14
        if O[y, x] > 0:
            o = int(O[y, x])
            if o == 3: t = CROSSING
            else:
                t = ASPHALT | (0 if o == 1 else ROT(1))
                if o == 1 and y % 2 == 0: t |= YF
                if o == 2 and x % 2 == 0: t |= XF
        elif plate[y, x]:
            t = (22 if (x // 3 + y // 3) % 2 == 0 else 77) | fl
            if rng.rand() < 0.10: t = int(rng.choice(DUST)) | fl
            elif rng.rand() < 0.05: t = 19 | fl
        elif plate_edge[y, x]:
            t = CONCRETE_EDGE | ROT(r) if rng.rand() < 0.6 else int(rng.choice(DUST)) | fl
        elif n > 0.52:
            t = int(rng.choice(DUST_BRUSH if rng.rand() < 0.35 else DUST)) | fl
        elif rd > 0.58 and v > 0.45:
            t = int(rng.choice(RED)) | fl
        elif v > 0.62:
            t = int(rng.choice(BAKED)) | fl
        else:
            pool = RED if rd > 0.45 else (RED + DUST)
            t = int(rng.choice(pool)) | fl
        tex[y, x] = t

# Klippenring: Felswand-Kacheln (unpassierbar) wo der Ring steil ist
_c4 = np.stack([hgt, np.roll(hgt, -1, 1), np.roll(hgt, -1, 0), np.roll(np.roll(hgt, -1, 0), -1, 1)])
ring_cliff = ((_c4.max(0) - _c4.min(0)) > 34) & (ringw > 0.05)
ring_cliff[:, -1] = False; ring_cliff[-1, :] = False
_crng = np.random.RandomState(2223)
for _y, _x in zip(*np.nonzero(ring_cliff)):
    _dx, _dy = float(_x - RING_C[0]), float(_y - RING_C[1])
    _ca, _sa = abs(_dx), abs(_dy)
    _n = max(1e-6, math.hypot(_dx, _dy))
    if abs(_ca - _sa) / _n < 0.38:
        tex[_y, _x] = 18 | ROT((0 if _dx * _dy > 0 else 1) + 2 * int(_crng.randint(2)))
    else:
        _rot = (0 if _dy > 0 else 2) if _sa > _ca else (3 if _dx > 0 else 1)
        tex[_y, _x] = (46 if _crng.rand() < 0.5 else 71) | ROT(_rot)
print("Wueste-Klippenring: %d Felswand-Kacheln" % int(ring_cliff.sum()))

# ---- Objekte
feats = []     # (name, tx, ty, w, b, rot)
occ = np.zeros((H, W), dtype=bool)
HARD = road_near | base0 | base1          # hier nur gezielt gesetzte Objekte


def free(tx, ty, w, b, margin=0, blk=None):
    blk = HARD if blk is None else blk
    if tx - margin < 2 or ty - margin < 2 or tx + w + margin >= W - 2 or ty + b + margin >= H - 2: return False
    if occ[ty - margin:ty + b + margin, tx - margin:tx + w + margin].any(): return False
    return not blk[ty:ty + b, tx:tx + w].any()


def put(name, tx, ty, w=1, b=1, rot=None, margin=0, blk=None):
    if not free(tx, ty, w, b, margin, blk): return False
    occ[ty:ty + b, tx:tx + w] = True
    if rot is None: rot = int(rng.randint(0, 4)) * 90 if w == b else int(rng.randint(0, 2)) * 180
    feats.append((name, tx, ty, w, b, rot)); return True


def pick(lst): return lst[rng.randint(len(lst))]


BUSHES = ["arizonabush1", "arizonabush2", "arizonabush3", "arizonabush4"]
TREES = ["arizonatree1", "arizonatree2", "arizonatree3", "arizonatree4", "arizonatree5", "arizonatree6"]
ROCKS = ["Boulder1", "Boulder2", "Boulder3"]
GIANTS = ["GiantBoulder1", "GiantBoulder2", "GiantBoulder3"]
HUTS = ["LogCabin1", "LogCabin2", "LogCabin3", "LogCabin4", "LogCabin5", "BarbHUT", "BarbWarehouse3"]
BIGS = [("BarbWarehouse1", 2, 1), ("BarbWarehouse2", 2, 1), ("OldFactory", 2, 2), ("BarbTechRuin", 2, 1), ("WreckedBuilding9", 2, 2), ("WreckedBuilding16", 2, 2), ("WreckedBuilding17", 2, 2)]
RUINS = ["Ruin1", "Ruin3", "Ruin4", "Ruin5", "Ruin6", "Ruin7", "Ruin8", "Ruin9", "Ruin10", "miruin2", "WallSmashed", "WallCornerSmashed"]
JUNK = ["Wreck0", "Wreck1", "Wreck2", "Wreck3", "Wreck4", "Wreck5", "OilDrum5", "OilDrum10", "Pipe", "Pipe1", "Pipe2A", "Crate"]
CARS = ["BlueCar", "Chevy", "Pickup", "WreckedSuzukiJeep", "WreckedVertCampVan", "hoverwreck", "ModWreckS0", "ModWreckS1", "ModWreckS2",
        "ModWreckM0", "ModWreckM1", "ModWreckL0", "ModWreckB_BusBody", "ModWreckB_ScavTruckBody", "ModWreckB_B2JeepBody"]
SPECIAL = ["WaterTower", "Pylon", "Crane", "OilTower"]
LOOT = ["MFP_Armor_A1", "MFP_Axe_A0", "MFP_Armor_T1", "MFP_Armor_L1", "MFP_Basic_A3", "MFP_BladeArm_A0", "MFP_CarpetBomb_A0", "MFP_DrunkMissile_T0"]

# 1) Siedlungen: Kern aus Huetten/Hallen, Ruinen, Schrott, Wracks, Spezialobjekte
n_loot = 0
for sx, sy, sr, kind in SETTLE:
    if kind == 0 and sr >= 10: continue            # Basis West wird frei gehalten (nur Rand unten)
    if sr >= 14: continue                         # Festung Ost: eigene Behandlung
    cnt = {0: 7, 1: 8, 2: 6, 3: 4}[kind]
    for _ in range(cnt * 6):
        if cnt <= 0: break
        ang = rng.rand() * 2 * math.pi; rr = rng.rand() * sr * 0.8
        tx = int(sx + rr * math.cos(ang)); ty = int(sy + rr * math.sin(ang))
        r = rng.rand()
        if kind == 1: nm, w, b = (pick(RUINS), 1, 1) if r < 0.7 else pick(BIGS)
        elif kind == 2: nm, w, b = (pick(["Crane", "Pylon", "OilTower", "WaterTower"]), 1, 1) if r < 0.4 else ((pick(HUTS), 1, 1) if r < 0.7 else pick(BIGS))
        elif kind == 3: nm, w, b = (pick(["Crate", "barrier", "OilDrum5", "Pipe1"]), 1, 1) if r < 0.6 else (pick(HUTS), 1, 1)
        else: nm, w, b = (pick(HUTS), 1, 1) if r < 0.6 else (pick(SPECIAL), 1, 1) if r < 0.7 else pick(BIGS)
        if put(nm, tx, ty, w, b, margin=1): cnt -= 1
    for _ in range(int(sr * 2.2)):
        ang = rng.rand() * 2 * math.pi; rr = rng.rand() * (sr + 4)
        tx = int(sx + rr * math.cos(ang)); ty = int(sy + rr * math.sin(ang))
        r = rng.rand()
        nm = pick(JUNK) if r < 0.45 else (pick(CARS) if r < 0.7 else (pick(BUSHES) if r < 0.85 else pick(ROCKS)))
        put(nm, tx, ty, 1, 1)
    if kind != 3 and n_loot < 12:                  # Beute-Teile (nur im MF-Modus wirksam, sonst Energiefass)
        for _ in range(20):
            tx = int(sx + rng.randint(-sr // 2, sr // 2 + 1)); ty = int(sy + rng.randint(-sr // 2, sr // 2 + 1))
            if put(pick(LOOT), tx, ty, 1, 1): n_loot += 1; break

# 2) Basis West: Rand als Schutt (Ruinen, Wracks, Fass-Haufen), Innenraum frei
for _ in range(220):
    ang = rng.rand() * 2 * math.pi; rr = 13 + rng.rand() * 7
    tx = int(P0[0] + rr * math.cos(ang)); ty = int(P0[1] + rr * math.sin(ang))
    r = rng.rand()
    put(pick(RUINS) if r < 0.2 else (pick(CARS) if r < 0.4 else (pick(JUNK) if r < 0.7 else pick(BUSHES))), tx, ty, 1, 1)
# 3) Festung Ost: Mauer-Ruinen und Wracks am Rand
for _ in range(260):
    ang = rng.rand() * 2 * math.pi; rr = 16 + rng.rand() * 8
    tx = int(P1[0] + rr * math.cos(ang)); ty = int(P1[1] + rr * math.sin(ang))
    r = rng.rand()
    put(pick(RUINS) if r < 0.25 else (pick(CARS) if r < 0.5 else (pick(JUNK) if r < 0.75 else pick(ROCKS))), tx, ty, 1, 1)

# 4) Freiflaeche: sparsam Felsen, Riesenfelsen, Buesche, einzelne Baeume (der leere Eindruck ueberwiegt)
ys_, xs_ = np.nonzero(~HARD & ~plate)
for i in rng.permutation(len(ys_)):
    ty, tx = int(ys_[i]), int(xs_[i])
    r = rng.rand(); dn = dust_n[ty, tx]
    if r < 0.012 + 0.016 * (1 - dn) + 0.010 * east[ty, tx]: put(pick(ROCKS), tx, ty, 1, 1)
    elif r < 0.020 + 0.004 * east[ty, tx] and rng.rand() < 0.35: put(pick(GIANTS), tx, ty, 2, 2, margin=2)
    elif r < 0.050 and dn > 0.50: put(pick(BUSHES), tx, ty, 1, 1)
    elif r < 0.053: put(pick(TREES), tx, ty, 1, 1)
    elif r < 0.0555: put(pick(RUINS), tx, ty, 1, 1)
    elif r < 0.0575: put(pick(JUNK[:6] + CARS[:6]), tx, ty, 1, 1)
# Felsgrat: Felsbrocken entlang des Grats (ausser an den Durchgaengen)
for y in range(4, H - 4):
    for _ in range(2):
        x = int(RIDGE_X + 2.5 * math.sin(y / 17.0) + rng.randint(-5, 6))
        if abs(y - GATE[1]) < 12 or abs(y - PASS[1]) < 10: continue
        if rng.rand() < 0.5: put(pick(GIANTS), x, y, 2, 2, margin=0) or put(pick(ROCKS), x, y, 1, 1)

# ---- Oelquellen
oils = []
def oil_group(px, py, n, spread=3):
    k = 0; tries = 0
    while k < n and tries < 400:
        tries += 1
        tx = int(px + rng.randint(-spread, spread + 1)); ty = int(py + rng.randint(-spread, spread + 1))
        if 4 < tx < W - 5 and 4 < ty < H - 5 and not HARD[ty, tx] and not occ[ty - 1:ty + 2, tx - 1:tx + 2].any() and not plate[ty, tx]:
            occ[ty, tx] = True; oils.append((tx, ty)); k += 1
oil_group(P0[0] + 14, P0[1] - 2, 4, 3); oil_group(P0[0] - 3, P0[1] + 15, 3, 3); oil_group(P0[0] + 6, P0[1] - 17, 3, 3)    # Westen: 10 Quellen
for sx, sy, sr, kind in SETTLE[1:-1]:
    oil_group(sx + int((sr + 3) * math.cos(sx)), sy + int((sr + 3) * math.sin(sy)), 2 if kind != 3 else 1, 3)
oil_group(P1[0] - 18, P1[1] + 4, 4, 3); oil_group(P1[0] + 4, P1[1] + 19, 3, 3); oil_group(P1[0] - 6, P1[1] - 16, 3, 3)

# Spielerflaechen frei raeumen
def clear_around(px, py, rx, ry):
    global feats
    keep = []
    for f in feats:
        fx, fy = f[1] + f[3] / 2.0, f[2] + f[4] / 2.0
        if abs(fx - px) <= rx and abs(fy - py) <= ry: occ[f[2]:f[2] + f[4], f[1]:f[1] + f[3]] = False
        else: keep.append(f)
    feats = keep
clear_around(*P0, 11, 11); clear_around(*P1, 13, 13)
# Klippenring: keine Objekte auf der Felswand; Belagerungs-Artillerie (3 Gruppen zu 2) am Innenrand des Plateaus
feats = [f for f in feats if not ring_cliff[f[2]:f[2] + f[4], f[1]:f[1] + f[3]].any()]
occ[:] = False
for f in feats: occ[f[2]:f[2] + f[4], f[1]:f[1] + f[3]] = True
arty_spots = []
for _ga in (160.0, 215.0, 95.0):
    for _mem in (-1, 1):
        _best = None
        for _da in np.linspace(-14, 14, 15):
            _a = math.radians(_ga + _da + _mem * 4.0)
            for _rad in (RING_IN + RING_FACE + 1.6, RING_IN + RING_FACE + 2.6, RING_IN + RING_FACE + 3.6):
                _tx = int(round(RING_C[0] + _rad * math.cos(_a))); _ty = int(round(RING_C[1] + _rad * math.sin(_a)))
                if not (4 <= _tx < W - 4 and 4 <= _ty < H - 4): continue
                if ringw[_ty, _tx] < 0.95 or ring_cliff[_ty - 1:_ty + 2, _tx - 1:_tx + 2].any() or road_near[_ty, _tx] or occ[_ty, _tx]: continue
                if any(abs(_tx - ox) < 3 and abs(_ty - oy) < 3 for ox, oy in arty_spots): continue
                if _best is None or abs(_da) < _best[0]: _best = (abs(_da), _tx, _ty)
        if _best is not None:
            arty_spots.append((_best[1], _best[2])); clear_around(_best[1] + 0.5, _best[2] + 0.5, 1.5, 1.5)
json.dump({"ring_in": RING_IN, "city_r": RING_IN - 1, "center": list(RING_C), "spots": arty_spots},
          open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "wueste_arty_spots.json"), "w"), indent=1)
print("Wueste-Klippenring: %d Artillerie-Stellungen %s" % (len(arty_spots), arty_spots))

# ---- Gebaeude
structs = []
def S(name, tx, ty, w=1, b=1, rot=0, player=0):
    structs.append({"name": name, "position": [int((tx + w / 2.0) * 128), int((ty + b / 2.0) * 128), 0], "rotation": [rot, 0, 0], "startpos": player, "modules": 0})
def base(px, py, player, np_look, rim, towers):
    sfx = "-Orig" if np_look else ""        # New Paradigm benutzt die Original-Gebaeudemodelle
    S("A0CommandCentre" + sfx, px - 4, py - 4, 2, 2, 0, player)   # (18.11.) HQ wieder 2x2
    S("A0PowerGenerator" + sfx, px - 1, py - 4, 1, 1, 0, player)
    S("A0ResearchFacility" + sfx, px - 4, py - 1, 1, 1, 0, player)
    S("A0LightFactory" + sfx, px + 2, py - 4, 2, 1, 0, player)
    S("A0CyborgFactory" + sfx, px + 2, py - 1, 2, 1, 0, player)
    S("A0RepairCentre3" + sfx, px - 1, py + 2, 1, 1, 0, player)
    for a in (45, 135, 225, 315):
        gx = int(px + rim * math.cos(math.radians(a))); gy = int(py + rim * math.sin(math.radians(a)))
        S(towers[0], gx, gy, 1, 1, 0, player)
    for gx, gy in ((px - rim, py), (px + rim, py), (px, py - rim), (px, py + rim)):
        S(towers[1], gx, gy, 1, 1, 0, player)
base(P0[0], P0[1], 0, False, 9, ("A0BaBaGunTower", "A0BaBaBunker"))
base(P1[0], P1[1], 1, True, 11, ("GuardTower1MG-Orig", "GuardTower1-Orig"))
# New Paradigm: Vorposten (Wachtuerme) an den Siedlungen im Osten
for sx, sy, sr, kind in SETTLE:
    if sx > 150 and kind == 3 and (sx, sy) != P1:
        for dxp, dyp in ((-3, 0), (3, 0), (0, -3), (0, 3)):
            S("GuardTower1MG-Orig", sx + dxp, sy + dyp, 1, 1, 0, 1)

# ---- Held (Mission): ein Scav-Infanterist nahe der Basis West
HERO_ID = 9001

# ---- Dateien schreiben
os.makedirs(OUTDIR, exist_ok=True)
D = os.path.join(OUTDIR, "desert"); shutil.rmtree(D, ignore_errors=True)
MAPDIR = os.path.join(D, "multiplay", "maps", "2c-Wueste")
os.makedirs(MAPDIR, exist_ok=True)
with open(os.path.join(MAPDIR, "game.map"), "wb") as f:
    f.write(b"map " + struct.pack("<III", 10, W, H))
    for y in range(H):
        for x in range(W):
            f.write(struct.pack("<HB", int(tex[y, x]) & 0xFFFF, int(np.clip(hgt[y, x], 0, 255))))
    f.write(struct.pack("<II", 1, 0))   # keine Tore
shutil.copy(TTP, os.path.join(MAPDIR, "ttypes.ttp"))
fj = {}
for i, (nm, tx, ty, w, b, rot) in enumerate(feats):
    wx = (tx + w / 2.0) * 128; wy = (ty + b / 2.0) * 128
    fj["feature_%04d" % (i + 1)] = {"name": nm, "position": [int(wx), int(wy), 0], "rotation": [int(rot), 0, 0]}
n0 = len(fj)
for j, (tx, ty) in enumerate(oils):
    fj["feature_%04d" % (n0 + j + 1)] = {"name": "OilResource", "position": [tx * 128 + 64, ty * 128 + 64, 0], "rotation": [0, 0, 0]}
json.dump(fj, open(os.path.join(MAPDIR, "feature.json"), "w"))
dj = {}; did = 1
for p, (px, py) in enumerate((P0, P1)):
    for k in range(4):
        ox = (k % 2) * 2 - 1; oy = (k // 2) * 2 - 1
        dj["droid_%04d" % did] = {"id": did, "position": [int((px + ox * 1.5) * 128 + 64), int((py + 5 + oy * 1.5) * 128 + 64), 0], "rotation": [0, 0, 0], "startpos": p, "template": "ConstructorDroid"}
        did += 1
dj["droid_%04d" % did] = {"id": HERO_ID, "position": [int((P0[0] + 3) * 128 + 64), int((P0[1] + 6) * 128 + 64), 0], "rotation": [0, 0, 0], "startpos": 0, "template": "BaBaPunk"}
json.dump(dj, open(os.path.join(MAPDIR, "droid.json"), "w"), indent=1)
json.dump({"structure_%04d" % (i + 1): s for i, s in enumerate(structs)}, open(os.path.join(MAPDIR, "struct.json"), "w"), indent=1)

# Marken fuer das Missionsskript (Weltkoordinaten = Kachel * 128)
def area(name, x0, y0, x1, y1): return {"label": name, "pos1": [x0 * 128, y0 * 128], "pos2": [x1 * 128, y1 * 128], "triggered": 0}
labels = {
    "area_0": area("westBase", P0[0] - 18, P0[1] - 18, P0[0] + 18, P0[1] + 18),
    "area_1": area("eastGate", GATE[0] - 9, GATE[1] - 7, GATE[0] + 9, GATE[1] + 7),
    "area_2": area("eastFortress", P1[0] - 20, P1[1] - 20, P1[0] + 20, P1[1] + 20),
    "area_3": area("hillHold", 62, 140, 80, 160),     # Siedlung am Hang: hier gilt "Halten"
    "object_0": {"label": "heroRico", "id": HERO_ID, "player": 0, "type": 0, "triggered": -1},
}
json.dump(labels, open(os.path.join(MAPDIR, "labels.json"), "w"), indent=1)
with open(os.path.join(D, "multiplay", "maps", "2c-Wueste.gam"), "wb") as f:
    f.write(b"game" + struct.pack("<II", 8, 0) + struct.pack("<I", 2) + struct.pack("<IIII", 0, 0, W, H) + b"\0" * 20)
open(os.path.join(D, "Sk-Wueste-T1.addon.lev"), "w", newline="\r\n").write(
    '// Wuestenkarte (Combot/Scavenger-Mod): Scav-Karte 3\nlevel   Sk-Wueste-T1\nplayers 2\ntype    14\ndataset MULTI_CAM_1\ngame    "multiplay/maps/2c-Wueste.gam"\n')

zp = os.path.join(OUTDIR, "2c-Wueste.wz")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
    for root, _d, files in os.walk(D):
        for fn in sorted(files):
            p = os.path.join(root, fn); z.write(p, os.path.relpath(p, D))
print("Karte %dx%d, Objekte %d, Beute %d, Oelquellen %d, Gebaeude %d, Paket %s (%d KB)" % (W, H, len(feats), n_loot, len(oils), len(structs), zp, os.path.getsize(zp) // 1024))

# ---- Vorschau (Draufsicht)
from PIL import Image, ImageDraw
SC = 4
prev = Image.new("RGB", (W * SC, H * SC))
pix = prev.load()
AVG = {}
def tile_color(tid):
    if tid not in AVG:
        p = "/tmp/claude-0/cmp/base/texpages/tertilesc1hw-128/tile-%02d.png" % tid
        AVG[tid] = tuple(int(c) for c in np.asarray(Image.open(p).convert("RGB").resize((8, 8))).reshape(-1, 3).mean(0))
    return AVG[tid]
hn = (hgt - hgt.min()) / float(max(1, hgt.max() - hgt.min()))
for y in range(H):
    for x in range(W):
        c = tile_color(int(tex[y, x]) & 0x1FF)
        sh = 0.8 + 0.4 * hn[y, x]
        c = tuple(min(255, int(v * sh)) for v in c)
        for j in range(SC):
            for i in range(SC): pix[x * SC + i, y * SC + j] = c
dr = ImageDraw.Draw(prev)
def col(nm):
    if nm.startswith(("Giant", "Boulder")): return (120, 110, 100)
    if nm.startswith(("arizonabush", "arizonatree")): return (40, 120, 40)
    if nm.startswith(("MFP_",)): return (255, 0, 255)
    if nm.startswith(("Log", "Barb", "Old", "Wrecked", "Ruin", "miruin", "Wall")): return (190, 110, 60)
    return (230, 200, 60)
for nm, tx, ty, w, b, rot in feats:
    if w >= 2 or b >= 2: dr.rectangle((tx * SC, ty * SC, (tx + w) * SC - 1, (ty + b) * SC - 1), fill=col(nm))
    else: dr.rectangle((tx * SC + 1, ty * SC + 1, tx * SC + 2, ty * SC + 2), fill=col(nm))
for tx, ty in oils: dr.ellipse((tx * SC - 3, ty * SC - 3, tx * SC + 5, ty * SC + 5), fill=(0, 0, 0), outline=(255, 255, 0), width=2)
for s in structs:
    px, py = s["position"][0] / 128.0, s["position"][1] / 128.0
    dr.rectangle((px * SC - 3, py * SC - 3, px * SC + 3, py * SC + 3), fill=(0, 230, 0) if s["startpos"] == 0 else (230, 0, 0))
dr.line((RIDGE_X * SC, 0, RIDGE_X * SC, H * SC), fill=(255, 255, 255), width=1)
prev.save(os.path.join(OUTDIR, "wueste_vorschau.png"))
