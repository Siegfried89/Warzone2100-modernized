"""wuestenland.py [AUSGABE] - Testkarte "Wuestenland" (4 Spieler, 160x160, Arizona). Wunsch 22.11. 18:27:
"eine schoene offene Map (Wueste) ... alle bereits gemachten Fixes (Texturen nicht hart abschneiden) ... Architektur soll SINN machen
(nicht ueberall Bahnuebergaenge, sondern nur da wo es Sinn macht) ... Wohngebiete mit Industriekomplexen abwechseln ... ein PAAR Huegel
und mehrlagige Berge (wie Projekt Mission 2 mit dem Sensorturm, Weg schlaengelt sich spiralfoermig hoch) ... Startgebiet genug flacher
Platz - aber nicht komplett plan, sondern viele kleine Erderhebungen, im Grossen flach."

Gestaltung:
 - Boden nur aus reinen Bodenkacheln (keine Abzieh-Kacheln) -> die Engine blendet die Bodenarten weich ueber jeden Eckpunkt
   (Gelbsand-Duenen, heller Sand, roter Fels-Boden, rissiger Lehm in Trockenseen, Gruen an der Oase). Abzieh-Kacheln nur fuer
   Asphalt, alte Gleise und Felswaende.
 - Hoehen: grosse sanfte Wellen + ueberall kleine Bodenwellen (auch im flachen Startgebiet), wenige Huegel, ein dreistufiger Berg
   mit Felswaenden und einer spiralfoermigen Erdstrasse bis zum Gipfel (Funkturm), ein zweistufiger Tafelberg im Westen.
 - Stadt in der Mitte: Wohnviertel im Westen (versetzte Strassen, nur T-Kreuzungen als gepflasterte Plaetze), Geschaeftszentrum mit
   Hochhaeusern am Platz, Industrie im Osten (Fabrik, Lagerhallen, Kuehlturm, Kraftwerk, Rohre, Kraene) am Gleisanschluss.
 - Fernstrasse West-Ost suedlich der Stadt; Zubringer zu den vier Startplaetzen. Alte Bahnlinie parallel suedlich der Fernstrasse
   mit Bahnhof; Bahnuebergaenge (mit Schranken) nur dort, wo die Zubringer zu den Basen und der Industrie-Anschluss das Gleis kreuzen.
 - Oase mit Teich und Palmen nordwestlich der Stadt, davon ein Kanal nach Westen (Bruecken-Test), Tankstelle an der Fernstrasse,
   verlassenes Dorf im Sueden, Wracks sparsam.
Schreibt <AUSGABE>/4c-Wuestenland.wz und wuestenland_vorschau.png."""
import os, sys, json, struct, math, zipfile, shutil
import numpy as np
from PIL import Image, ImageDraw

OUTDIR = sys.argv[1] if len(sys.argv) > 1 else "/home/claude/w/maps_out"
W = H = 160
NAME = "4c-Wuestenland"
rng = np.random.RandomState(16022)
TTP = "/tmp/claude-0/cmp/base/wrf/cam1/cam1a/ttypes.ttp"
ROT = lambda r: (r & 3) << 12
XF, YF = 0x8000, 0x4000

# ---------------------------------------------------------------- Rauschen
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


yy, xx = np.mgrid[0:H + 1, 0:W + 1].astype(np.float64)   # Eckpunkt-Raster (Hoehe und Bodenart je Eckpunkt)

# ---------------------------------------------------------------- Orte
P = [(30, 132), (134, 28), (30, 30), (134, 132)]            # Startplaetze 0..3 (0 = Spieler, gross und flach)
START_R = [24, 17, 17, 17]
TOWN = (82, 80)
HWY_Y = 96                                                   # Fernstrasse
RAIL_Y = 104                                                 # alte Bahnlinie
MAIN_X = 82                                                  # Hauptstrasse Nord-Sued
NORTH_Y = 30                                                 # Nordstrasse (Startplaetze 1 und 2)
MTN = (128, 66); MTN_R = [21, 15.5, 10, 5.2]                 # Berg: Fuss, Stufe 1, Stufe 2, Gipfel
MTN_H = [None, 112, 172, 232]
MESA = (40, 72); MESA_R = [11, 7.5, 4]; MESA_H = [None, 100, 150]
POND = (60, 58); POND_R = 4.2
CANAL = [(60, 58), (36, 58), (36, 62), (22, 62)]             # Kanal West (Bruecken-Test)

# ---------------------------------------------------------------- Hoehen (0..255, Weltmass = x2)
big = vnoise(48, 1) - 0.5
mid = vnoise(16, 2) - 0.5
dune_r = np.abs(vnoise(7, 3) - 0.5) * 2                       # Duenenkaemme
micro = (vnoise(3.2, 4) - 0.5) + 0.6 * (vnoise(1.7, 5) - 0.5)
h = 52 + 26 * big + 9 * mid + 10 * micro   # (Wunsch: ueberall kleine Bodenwellen) 
dune_zone = smooth01((vnoise(36, 6) - 0.52) * 6)
h += dune_zone * 10 * (1 - dune_r)


def dist(px, py): return np.hypot(xx - px, yy - py)


def flatten(px, py, r, level=None, keep_micro=1.0, edge=8.0):
    """grosse Formen ausgleichen (bis r flach, dann weich auslaufen), kleine Bodenwellen bleiben"""
    global h
    d = dist(px, py)
    w = 1 - smooth01((d - r) / edge)
    lv = level if level is not None else float(h[int(py), int(px)] - 7 * micro[int(py), int(px)])
    target = lv + keep_micro * 10 * micro + 1.5 * (vnoise(6, 40 + int(px), W + 1, H + 1) - 0.5) * keep_micro
    h = h * (1 - w) + target * w


for i, (px, py) in enumerate(P):
    flatten(px, py, START_R[i], level=52 if i == 0 else None, keep_micro=1.0, edge=10)
flatten(TOWN[0], TOWN[1], 30, level=50, keep_micro=0.35, edge=10)
flatten(104, 132, 14, level=44, keep_micro=0.15, edge=8)       # Trockensee Sued (rissiger Lehm)
flatten(18, 46, 9, level=48, keep_micro=0.2, edge=6)          # Trockensee Nordwest

# sanfte Huegel (wenige)
for (cx, cy, hh, rr) in ((62, 122, 26, 7), (102, 120, 20, 6), (58, 40, 30, 8), (150, 108, 24, 7), (14, 92, 22, 6), (98, 30, 18, 6)):
    h += hh * np.exp(-(dist(cx, cy) / rr) ** 2) * (0.85 + 0.3 * vnoise(5, cx + cy))

# Fernstrasse, Zubringer, Bahndamm: Langsrichtung glaetten
def corridor_mask(x0, y0, x1, y1, half):
    m = np.zeros_like(h, dtype=bool)
    m[max(0, min(y0, y1) - half):max(y0, y1) + half + 2, max(0, min(x0, x1) - half):max(x0, x1) + half + 2] = True
    return m


ROADS = [  # (x0, y0, x1, y1) waagerecht oder senkrecht, Asphalt
    (3, HWY_Y, 156, HWY_Y),                       # Fernstrasse
    (MAIN_X, 56, MAIN_X, HWY_Y),                  # Hauptstrasse durch die Stadt
    (MAIN_X, NORTH_Y, MAIN_X, 50),                # Hauptstrasse Nord (bis vor das Viertel Nord)
    (34, NORTH_Y, 128, NORTH_Y),                  # Nordstrasse zwischen Startplatz 2 und 1
    (P[0][0], HWY_Y, P[0][0], P[0][1] - 9),       # Zubringer Startplatz 0
    (P[3][0], HWY_Y, P[3][0], P[3][1] - 9),       # Zubringer Startplatz 3
    (P[2][0], NORTH_Y, P[2][0], 40),              # Zufahrt Startplatz 2 (kurz)
    (MAIN_X, HWY_Y, MAIN_X, RAIL_Y - 2),          # Bahnhofszufahrt (endet am Bahnsteig)
    # Stadtstrassen (versetzt: nur T-Kreuzungen)
    (60, 72, MAIN_X, 72), (64, 78, MAIN_X, 78), (60, 84, MAIN_X, 84), (64, 90, MAIN_X, 90),
    (66, 72, 66, 78), (72, 78, 72, 84), (66, 84, 66, 90),
    (MAIN_X, 86, 112, 86),                        # Industriestrasse Ost
    (MAIN_X, 62, 100, 62),                        # Viertel Nord
]
for (x0, y0, x1, y1) in ROADS:
    if y0 == y1:
        for x in range(min(x0, x1), max(x0, x1) + 1):
            col = slice(max(0, y0 - 2), y0 + 4)
            h[col, x] = h[col, x].mean() * 0.7 + h[col, x] * 0.3
    else:
        for y in range(min(y0, y1), max(y0, y1) + 1):
            row = slice(max(0, x0 - 2), x0 + 4)
            h[y, row] = h[y, row].mean() * 0.7 + h[y, row] * 0.3
# Laengsglaettung der Fernstrasse und des Bahndamms
for yv in (HWY_Y, RAIL_Y):
    band = slice(yv - 1, yv + 3)
    from scipy.ndimage import uniform_filter1d
    h[band, :] = uniform_filter1d(h[band, :], 9, axis=1)

# ---------------------------------------------------------------- Berg mit Stufen und Spiralstrasse
ang = np.arctan2(yy - MTN[1], xx - MTN[0])
wob = 1.4 * np.sin(3 * ang + 0.7) + 0.9 * np.sin(5 * ang + 2.1) + 0.6 * (vnoise(4, 77) - 0.5) * 2
dm = dist(*MTN) + wob
base_lvl = float(h[MTN[1], MTN[0]])
mtn_h = np.full_like(h, -1.0)
# Fuss: Schuttkegel steigt von 0 auf Stufe 1 kurz vor der Wand (steiler Ring = Felswand)
scree = base_lvl + 0.45 * (MTN_H[1] - base_lvl) * smooth01((MTN_R[0] - dm) / (MTN_R[0] - MTN_R[1] - 1.4))
foot = np.where(dm < MTN_R[0], scree, -1)
foot = np.where(dm < MTN_R[1] + 1.4, base_lvl + 0.45 * (MTN_H[1] - base_lvl) + 0.55 * (MTN_H[1] - base_lvl) * smooth01((MTN_R[1] + 1.4 - dm) / 1.4), foot)
mtn_h = np.maximum(mtn_h, foot)
mtn_h = np.where(dm < MTN_R[1], MTN_H[1] + 2 * micro, mtn_h)
mtn_h = np.where(dm < MTN_R[2], MTN_H[2] + 2 * micro, mtn_h)
mtn_h = np.where(dm < MTN_R[3], MTN_H[3] + 1.5 * micro, mtn_h)
h = np.where(mtn_h > 0, np.maximum(h, mtn_h), h)

# Spiralstrasse: Polyline (r, Winkel, Hoehe) - beginnt unten im Suedwesten, gegen den Uhrzeiger hinauf
spiral = []
a0 = math.radians(160)
legs = [  # (Winkel-Ende Grad, Radius-Anfang, Radius-Ende, Hoehe-Anfang, Hoehe-Ende)
    (60, MTN_R[0] + 2.5, (MTN_R[0] + MTN_R[1]) / 2, base_lvl, MTN_H[1]),     # Rampe durch die Fusswand
    (-60, (MTN_R[1] + MTN_R[2]) / 2 + 0.6, (MTN_R[1] + MTN_R[2]) / 2, MTN_H[1], MTN_H[1]),   # Stufe 1 entlang
    (-170, (MTN_R[1] + MTN_R[2]) / 2, (MTN_R[2] + MTN_R[3]) / 2 + 0.4, MTN_H[1], MTN_H[2]),  # Rampe auf Stufe 2
    (-250, (MTN_R[2] + MTN_R[3]) / 2, (MTN_R[2] + MTN_R[3]) / 2, MTN_H[2], MTN_H[2]),       # Stufe 2 entlang
    (-320, (MTN_R[2] + MTN_R[3]) / 2, MTN_R[3] * 0.4, MTN_H[2], MTN_H[3]),                 # Rampe zum Gipfel
]
cur = 160.0
for (aend, r0, r1, z0, z1) in legs:
    n = max(8, int(abs(aend - cur) / 3))
    for k in range(n + 1):
        t = k / n
        a = math.radians(cur + (aend - cur) * t)
        r = r0 + (r1 - r0) * t
        spiral.append((MTN[0] + r * math.cos(a), MTN[1] + r * math.sin(a), z0 + (z1 - z0) * smooth01(t)))
    cur = aend
sp = np.array(spiral)
# Strassen-Korridor einpraegen (Breite ~3 Felder), Hoehe der Strasse, weich in die Umgebung
road_on = np.zeros_like(h, dtype=bool)
best_d = np.full_like(h, 1e9); best_z = np.zeros_like(h)
for (sx, sy, sz) in sp:
    d = np.hypot(xx - sx, yy - sy)
    m = d < best_d
    best_d = np.where(m, d, best_d); best_z = np.where(m, sz, best_z)
road_w = smooth01((2.6 - best_d) / 1.2)
h = h * (1 - road_w) + (best_z + 0.8 * micro) * road_w
road_on = best_d < 1.6
summit = (int(round(sp[-1][0])), int(round(sp[-1][1])))

# Tafelberg West (zwei Stufen, Rampe im Osten = natuerliche Schulter)
angm = np.arctan2(yy - MESA[1], xx - MESA[0])
dmm = dist(*MESA) + 0.9 * np.sin(4 * angm + 1.3) + 0.5 * (vnoise(4, 88) - 0.5) * 2
ml = float(h[MESA[1], MESA[0]])
mh = np.where(dmm < MESA_R[0], ml + 0.4 * (MESA_H[1] - ml) * smooth01((MESA_R[0] - dmm) / (MESA_R[0] - MESA_R[1] - 1.2)), -1)
mh = np.where(dmm < MESA_R[1] + 1.2, ml + 0.4 * (MESA_H[1] - ml) + 0.6 * (MESA_H[1] - ml) * smooth01((MESA_R[1] + 1.2 - dmm) / 1.2), mh)
mh = np.where(dmm < MESA_R[1], MESA_H[1] + 2 * micro, mh)
mh = np.where(dmm < MESA_R[2], MESA_H[2] + 1.5 * micro, mh)
ramp = np.exp(-((angm - 0.0) / 0.32) ** 2) * (dmm < MESA_R[0] + 1) * (dmm > MESA_R[2])   # Schulter nach Osten: sanfter
mh = np.where(ramp > 0.2, ml + (MESA_H[1] - ml) * smooth01((MESA_R[0] + 1 - dmm) / (MESA_R[0] + 1 - MESA_R[2])), mh)
h = np.where(mh > 0, np.maximum(h, mh), h)

# Teich und Kanal: Wasser liegt in einer Mulde
water = np.zeros((H, W), dtype=bool)
dp = dist(*POND)
h = np.where(dp < POND_R + 3, h - 10 * smooth01((POND_R + 3 - dp) / 3), h)
canal_tiles = set()
for (ax, ay), (bx, by) in zip(CANAL[:-1], CANAL[1:]):
    if ay == by:
        for x in range(min(ax, bx), max(ax, bx) + 1): canal_tiles.add((x, ay)); canal_tiles.add((x, ay + 1))
    else:
        for y in range(min(ay, by), max(ay, by) + 1): canal_tiles.add((ax, y)); canal_tiles.add((ax + 1, y))
for ty in range(H):
    for tx in range(W):
        if math.hypot(tx + 0.5 - POND[0], ty + 0.5 - POND[1]) < POND_R or (tx, ty) in canal_tiles:
            water[ty, tx] = True
for (tx, ty) in canal_tiles:
    h[max(0, ty - 1):ty + 3, max(0, tx - 1):tx + 3] -= 3

h = np.clip(h, 6, 250)

# ---------------------------------------------------------------- Bodenarten je Eckpunkt
Y_, S_, R_, M_, G_, C_, WA_, K_ = range(8)
g = np.full((H + 1, W + 1), S_, dtype=np.int32)
# Raender der Bodenzonen verwirbeln (Domain-Warp), damit keine runden Kleckse entstehen
wx_ = (vnoise(9, 31) - 0.5) * 10; wy_ = (vnoise(9, 32) - 0.5) * 10
def warped(scale, seed):
    base = vnoise(scale, seed, W + 21, H + 21)
    ix = np.clip(np.round(xx + 10 + wx_).astype(int), 0, W + 20); iy = np.clip(np.round(yy + 10 + wy_).astype(int), 0, H + 20)
    return base[iy, ix]
red_n = warped(22, 11); yel_n = warped(30, 12); var_n = 0.6 * warped(6, 13) + 0.4 * vnoise(2.5, 14)
g = np.where(smooth01((warped(36, 6) - 0.52) * 6) > 0.45, Y_, g)
g = np.where((red_n > 0.56) & (dune_zone < 0.6), R_, g)
g = np.where((yel_n > 0.62) & (g == S_), Y_, g)
g = np.where((var_n > 0.72) & (g == S_), R_, g)
# Berg und Tafelberg: Fels-Boden, Huegel rotbraun
g = np.where(dm < MTN_R[0] + 3, R_, g)
g = np.where(dmm < MESA_R[0] + 2, R_, g)
# Trockenseen: rissiger Lehm mit Sandrand
lake1 = np.hypot(xx + wx_ * 0.9 - 104, (yy + wy_ * 0.9 - 132) * 1.25)   # Trockenseen: verwirbelter, laenglicher Rand
lake2 = np.hypot((xx + wx_ * 0.7 - 18) * 1.2, yy + wy_ * 0.7 - 46)
g = np.where(lake1 < 11 + 2.5 * (vnoise(4, 21) - 0.5), M_, g)
g = np.where(lake2 < 7 + 2 * (vnoise(4, 22) - 0.5), M_, g)
# Startplaetze: heller Sand mit rotem Fleck (Bauflaeche) - Hauptstartplatz gemischt, nicht eintoenig
for i, (px, py) in enumerate(P):
    d = dist(px, py)
    g = np.where(d < START_R[i] * 0.75, np.where(var_n > 0.6, R_, S_), g)
# Oase gruen
g = np.where(dp < POND_R + 4.5 + 1.2 * (vnoise(4, 23) - 0.5), G_, g)
# Spiralstrasse: Erdweg (rotbraun auf hellem Fels: R neben Sand -> deutlich, aber weich)
on_v = best_d < 1.3
g = np.where(on_v, M_, g)

# Flaechen mit Pflaster (Beton): Plaetze, Industrie, Bahnsteig, Tankstelle, Startplatz-Kern
conc = np.zeros((H, W), dtype=bool)
def pave(x0, y0, x1, y1):
    conc[y0:y1 + 1, x0:x1 + 1] = True

PLAZA = (78, 75, 86, 83)
pave(*PLAZA)                                                  # Stadtplatz
pave(88, 70, 99, 80)                                          # Industrie A: Fabrik/Lager
pave(101, 80, 113, 92)                                        # Industrie B: Kraftwerk
pave(76, RAIL_Y - 2, 88, RAIL_Y - 1)                          # Bahnsteig
pave(46, HWY_Y - 4, 51, HWY_Y - 1)                            # Tankstelle
pave(summit[0] - 1, summit[1] - 1, summit[0] + 1, summit[1] + 1)   # Gipfelplateau (Funkturm)

# ---------------------------------------------------------------- Kacheln
PURE = {Y_: [9, 11], S_: [12], R_: [44, 48, 53, 54, 74, 76], M_: [5, 6, 7, 8], G_: [23], C_: [22, 77], WA_: [17]}
tex = np.zeros((H, W), dtype=np.int32)
corner = np.stack([g[:-1, :-1], g[:-1, 1:], g[1:, :-1], g[1:, 1:]])
for ty in range(H):
    for tx in range(W):
        c = list(corner[:, ty, tx])
        k = max(set(c), key=lambda v: (c.count(v), -v))
        lst = PURE[k]
        tex[ty, tx] = int(lst[rng.randint(len(lst))]) | ROT(rng.randint(4)) | (XF if rng.rand() < 0.5 else 0)
tex[conc] = np.vectorize(lambda _: int(PURE[C_][rng.randint(2)]) | ROT(rng.randint(4)))(tex[conc])
tex[water] = 17 | ROT(0)

# Asphalt-Strassen (Abzieh-Kacheln 59), Kreuzungen/Einmuendungen als gepflasterte Plaetze
road_tile = np.zeros((H, W), dtype=bool); road_dir = np.zeros((H, W), dtype=np.int32)   # 1 = waagerecht, 2 = senkrecht, 3 = Kreuzung
for (x0, y0, x1, y1) in ROADS:
    if y0 == y1:
        for x in range(min(x0, x1), max(x0, x1) + 1):
            road_dir[y0, x] |= 1; road_tile[y0, x] = True
    else:
        for y in range(min(y0, y1), max(y0, y1) + 1):
            road_dir[y, x0] |= 2; road_tile[y, x0] = True
junction = np.zeros((H, W), dtype=bool)
for ty in range(H):
    for tx in range(W):
        if not road_tile[ty, tx]: continue
        n = [road_tile[ty, tx - 1] if tx > 0 else False, road_tile[ty, tx + 1] if tx < W - 1 else False,
             road_tile[ty - 1, tx] if ty > 0 else False, road_tile[ty + 1, tx] if ty < H - 1 else False]
        horiz = n[0] or n[1]; vert = n[2] or n[3]
        if horiz and vert: junction[ty, tx] = True
for ty, tx in zip(*np.nonzero(junction)):                     # Platz 3x3 um jede Einmuendung
    conc[max(0, ty - 1):ty + 2, max(0, tx - 1):tx + 2] = True
for ty in range(H):
    for tx in range(W):
        if conc[ty, tx] and not water[ty, tx]:
            tex[ty, tx] = int(PURE[C_][rng.randint(2)]) | ROT(rng.randint(4))
        elif road_tile[ty, tx] and not water[ty, tx]:
            d = road_dir[ty, tx]
            base = 59 if rng.rand() > 0.08 else 37            # selten ein Riss
            if d == 1: tex[ty, tx] = base | ROT(0) | (XF if (tx % 2) else 0)
            else: tex[ty, tx] = base | ROT(1) | (YF if (ty % 2) else 0)
# Strassenenden (Zubringer am Startplatz, Bahnhofszufahrt): auslaufendes Stueck 47
for (x0, y0, x1, y1) in ROADS:
    if x0 == x1:
        for (yy0, out) in ((max(y0, y1), 2), (min(y0, y1), 0)):
            if not junction[yy0, x0] and not conc[yy0, x0] and road_tile[yy0, x0]:
                nb = road_tile[min(H - 1, yy0 + 1), x0] if out == 2 else road_tile[max(0, yy0 - 1), x0]
                if not nb: tex[yy0, x0] = 47 | ROT(1 if out == 2 else 3)

# Alte Bahnlinie (Abzieh-Kacheln): West-Ost auf RAIL_Y, Industrie-Anschluss nach Norden bei x=106 (Kreuzung mit der Fernstrasse)
rail = np.zeros((H, W), dtype=bool)
SPUR_X = 106
for tx in range(1, W - 1):
    rail[RAIL_Y, tx] = True
for ty in range(94, RAIL_Y):
    rail[ty, SPUR_X] = True
crossings = []
for ty, tx in zip(*np.nonzero(rail)):
    if road_tile[ty, tx] or conc[ty, tx]:
        crossings.append((tx, ty)); continue                   # Bahnuebergang / Bahnsteig: Strasse bleibt, Schranken als Objekte
    if ty == RAIL_Y and tx == SPUR_X: tex[ty, tx] = 72 | ROT(3)   # Abzweig nach Norden
    elif ty == RAIL_Y: tex[ty, tx] = 51 | ROT(1)
    elif ty == 94: tex[ty, tx] = 52 | ROT(2)                     # Gleisende am Kraftwerksgelaende (Prellbock)
    else: tex[ty, tx] = 51 | ROT(0)

# Felswaende: steile Kacheln (nicht auf der Spiralstrasse, nicht im Wasser)
hv = h.copy()
c4 = np.stack([hv[:-1, :-1], hv[:-1, 1:], hv[1:, :-1], hv[1:, 1:]])
steep = (c4.max(0) - c4.min(0)) > 19
road_tile_mask = (best_d[:-1, :-1] < 1.9) | (best_d[1:, 1:] < 1.9)
cliff = steep & ~road_tile_mask & ~water & ~road_tile & ~conc
gy, gx = np.gradient(hv)
for ty, tx in zip(*np.nonzero(cliff)):
    ddx = gx[ty, tx] + gx[ty + 1, tx + 1]; ddy = gy[ty, tx] + gy[ty + 1, tx + 1]
    if abs(ddx) > abs(ddy): rot = 3 if ddx > 0 else 1
    else: rot = 0 if ddy > 0 else 2
    tex[ty, tx] = int([18, 46, 71][rng.randint(3)]) | ROT(rot)
print("Felswand-Kacheln:", int(cliff.sum()), "Bahnuebergaenge/Bahnsteig:", crossings)

# ---------------------------------------------------------------- Objekte
feats = []
occ = np.zeros((H, W), dtype=bool)
occ |= road_tile | water | rail | cliff
occ[np.nonzero(road_on[:-1, :-1])] = True


def free(tx, ty, w=1, b=1, margin=0):
    if tx - margin < 1 or ty - margin < 1 or tx + w + margin >= W - 1 or ty + b + margin >= H - 1: return False
    return not occ[ty - margin:ty + b + margin, tx - margin:tx + w + margin].any()


def put(name, tx, ty, w=1, b=1, rot=None, margin=0, force=False):
    if not force and not free(tx, ty, w, b, margin): return False
    feats.append((name, tx, ty, w, b, int(rng.randint(4)) * 90 if rot is None else rot))
    occ[ty:ty + b, tx:tx + w] = True
    return True


def pick(lst): return lst[rng.randint(len(lst))]


# Startplaetze freihalten
keep = np.zeros((H, W), dtype=bool)
for i, (px, py) in enumerate(P):
    keep[max(0, py - START_R[i] + 4):py + START_R[i] - 4, max(0, px - START_R[i] + 4):px + START_R[i] - 4] = True

# Stadt: Wohnviertel West (Bloecke zwischen den Strassen) - kleine Haeuser, Gaerten, Mauern, Autos
HOUSES = ["LogCabin1", "LogCabin2", "LogCabin3", "LogCabin4", "LogCabin5", "BarbHUT"]
for ty in range(70, 93):
    for tx in range(58, 80):
        if occ[ty, tx] or conc[ty, tx]: continue
        nearroad = road_tile[max(0, ty - 1):ty + 2, max(0, tx - 1):tx + 2].any()
        if nearroad and rng.rand() < 0.55:
            put(pick(HOUSES), tx, ty)
        elif not nearroad and rng.rand() < 0.10:
            put(pick(["arizonatree1", "arizonatree2", "arizonatree3", "arizonabush1", "arizonabush2"]), tx, ty)
for (tx, ty) in ((61, 73), (70, 79), (63, 85), (75, 91), (68, 89)):
    put(pick(["BlueCar", "Chevy", "Pickup"]), tx, ty)
# Geschaeftszentrum: Hochhaeuser um den Platz, Laternen auf dem Platz
TOWERS = ["building1", "building2", "building3", "building7", "building8", "building11", "WaterBuilding", "WaterBuilding2", "WaterBuilding3"]
for (tx, ty) in ((76, 72), (86, 72), (76, 84), (86, 84), (88, 76), (74, 78), (84, 66), (76, 66)):
    put(pick(TOWERS), tx, ty, 2, 2, rot=0, force=False)
for (tx, ty) in ((79, 76), (85, 76), (79, 82), (85, 82)):
    put("IntroDecoLamp", tx, ty, force=True)
# Viertel Nord (an der Strasse y=62): gemischte kleine Gebaeude
for tx in range(84, 100, 3):
    put(pick(HOUSES + ["BarbWarehouse3"]), tx, 60); put(pick(HOUSES), tx + 1, 64)
# Industrie A: Fabrik, Lagerhallen, Kran, Rohre, Faesser
put("OldFactory", 89, 71, 2, 2, rot=0, force=True)
put("BarbWarehouse1", 92, 71, 2, 1, rot=0, force=True); put("BarbWarehouse2", 92, 73, 2, 1, rot=0, force=True)
put("BarbWarehouse1", 95, 71, 2, 1, rot=0, force=True); put("BarbTechRuin", 95, 73, 2, 1, rot=0, force=True)
put("bigcooltowr", 89, 76, 2, 2, rot=0, force=True)
put("Crane", 98, 72, force=True); put("Crane", 94, 78, force=True)
for k, (tx, ty) in enumerate(((92, 76), (93, 76), (96, 76), (97, 76), (97, 77))):
    put(["Pipe1A", "Pipe2A", "Pipe3A", "Pipe1", "Pipe"][k], tx, ty, force=True)
for (tx, ty) in ((91, 79), (92, 79), (98, 79), (99, 78)):
    put(pick(["OilDrum5", "OilDrum10", "OilDrum"]), tx, ty, force=True)
# Industrie B: Kraftwerk mit Kuehlturm, Strommasten, Labor, Gleisanschluss endet hier
put("nukepowstat", 103, 81, 2, 2, rot=0, force=True)
put("bigcooltowr", 108, 81, 2, 2, rot=0, force=True)
put("Powlab", 103, 89, 2, 2, rot=0, force=True)
put("Heavywepslab", 109, 89, 2, 2, rot=0, force=True)
put("WaterTower", 111, 84, force=True)
for ty in range(66, 96, 5):                                   # Stromleitung vom Kraftwerk nach Norden entlang x=114
    put("Pylon", 114, ty, force=False)
for (tx, ty) in ((104, 85), (110, 87), (101, 84)):
    put(pick(["OilDrum10", "OilDrum5"]), tx, ty, force=True)
# Bahnhof: Bahnsteig mit Gebaeude, Wartehaeuschen
put("BarbWarehouse3", 78, RAIL_Y - 2, force=True); put("LogCabin3", 86, RAIL_Y - 2, force=True)
# Schranken an jedem Bahnuebergang (beidseits der Strasse, vor und hinter dem Gleis)
for (tx, ty) in crossings:
    if conc[ty, tx]: continue
    if ty == RAIL_Y:                                           # Strasse Nord-Sued kreuzt das Gleis West-Ost
        put("BoomGateClosed" if tx != P[0][0] else "BoomGateOpen", tx - 1, ty - 1, force=True)
        put("BoomGateOpen", tx + 1, ty + 1, force=True)
    else:                                                      # Industrie-Anschluss kreuzt die Fernstrasse
        put("BoomGateOpen", tx - 1, ty - 1, force=True); put("BoomGateOpen", tx + 1, ty + 1, force=True)
# Tankstelle an der Fernstrasse
put("BarbHUT", 47, HWY_Y - 4, force=True); put("Pickup", 49, HWY_Y - 2, force=True)
put("OilDrum10", 46, HWY_Y - 2, force=True); put("OilDrum5", 51, HWY_Y - 4, force=True); put("IntroDecoLamp", 50, HWY_Y - 1, force=True)
# Oase: Palmen und Buesche um den Teich
for k in range(40):
    a = rng.rand() * 2 * math.pi; r = POND_R + 1 + rng.rand() * 4
    put(pick(["arizonatree1", "arizonatree2", "arizonatree4", "arizonatree5", "arizonatree6", "arizonabush3", "arizonabush4"]),
        int(POND[0] + r * math.cos(a)), int(POND[1] + r * math.sin(a)))
# verlassenes Dorf im Sueden
for k in range(14):
    put(pick(["Ruin1", "Ruin3", "Ruin4", "Ruin5", "Ruin6", "Ruin7", "Ruin8", "Ruin9", "Ruin10", "miruin2", "WallSmashed", "WallCornerSmashed"]),
        66 + rng.randint(-5, 6), 140 + rng.randint(-4, 5))
# Funkturm auf dem Gipfel + Felsen am Berg
put("AirTrafficControl", summit[0], summit[1], force=True)
for k in range(26):
    a = rng.rand() * 2 * math.pi; r = MTN_R[0] + 1 + rng.rand() * 5
    tx, ty = int(MTN[0] + r * math.cos(a)), int(MTN[1] + r * math.sin(a))
    if not keep[min(H - 1, max(0, ty)), min(W - 1, max(0, tx))]: put(pick(["Boulder1", "Boulder2", "Boulder3", "GiantBoulder1", "GiantBoulder2"]) if rng.rand() < 0.8 else "GiantBoulder3", tx, ty, *((2, 2) if False else (1, 1)))
for k in range(10):
    a = rng.rand() * 2 * math.pi; r = MESA_R[0] + 1 + rng.rand() * 3
    put(pick(["Boulder1", "Boulder2", "Boulder3"]), int(MESA[0] + r * math.cos(a)), int(MESA[1] + r * math.sin(a)))
# Wracks entlang der Fernstrasse (sparsam) und vereinzelt in der Wueste
for tx in (22, 58, 118, 146):
    put(pick(["WreckedSuzukiJeep", "WreckedVertCampVan", "ModWreckB_Body12SUP-Scav", "ModWreckB_BusBody", "Wreck3"]), tx, HWY_Y + 2)
# Wueste: vereinzelte Felsen, Buesche (Duenen kahl), riesige Felsbloecke ganz selten
for k in range(260):
    tx, ty = rng.randint(2, W - 3), rng.randint(2, H - 3)
    if keep[ty, tx] or conc[ty, tx]: continue
    gz = g[ty, tx]
    if gz == Y_ and rng.rand() < 0.7: continue
    if dist(*TOWN)[ty, tx] < 30: continue
    r = rng.rand()
    if r < 0.45: put(pick(["arizonabush1", "arizonabush2", "arizonabush3", "arizonabush4"]), tx, ty)
    elif r < 0.85: put(pick(["Boulder1", "Boulder2", "Boulder3"]), tx, ty)
    elif r < 0.96: put(pick(["GiantBoulder1", "GiantBoulder2", "GiantBoulder3"]), tx, ty, 2, 2, margin=1)
    else: put(pick(["ColossalBoulder1", "ColossalBoulder2", "ColossalBoulder3"]), tx, ty, 3, 3, margin=1)

# Oelquellen: je Startplatz 4 nah + 2 weiter, Industrie 3, Huegel/Trockenseen verteilt
oils = []
def oil(tx, ty):
    for dy in range(0, 3):
        for dx in range(0, 3):
            for sx, sy in ((tx + dx, ty + dy), (tx - dx, ty - dy)):
                if 2 <= sx < W - 2 and 2 <= sy < H - 2 and not occ[sy, sx] and not conc[sy, sx]:
                    oils.append((sx, sy)); occ[sy, sx] = True; return True
    return False
for i, (px, py) in enumerate(P):
    for (dx, dy) in ((-6, -4), (6, -4), (-5, 6), (6, 6), (-13, 2), (12, -11)):
        oil(px + dx, py + dy)
for (tx, ty) in ((100, 76), (97, 82), (112, 79), (104, 130), (108, 134), (18, 46), (62, 118), (150, 106), (40, 64), (60, 36), (128, 92), (80, 118), (82, 44), (146, 70)):
    oil(tx, ty)

# Gebaeude fuer "Basen" (die Engine entfernt sie je nach Lobby-Einstellung)
structs = []
def S(name, tx, ty, player, w=1, b=1):
    structs.append({"name": name, "position": [int((tx + w / 2.0) * 128), int((ty + b / 2.0) * 128), 0], "rotation": [0, 0, 0], "startpos": player})
    occ[ty:ty + b, tx:tx + w] = True
for i, (px, py) in enumerate(P):
    S("A0CommandCentre", px - 1, py - 1, i, 2, 2)
    S("A0LightFactory", px + 3, py - 2, i, 3, 3)
    S("A0ResearchFacility", px - 5, py - 2, i, 2, 2)
    S("A0PowerGenerator", px - 1, py + 3, i, 2, 2)

# ---------------------------------------------------------------- Dateien
os.makedirs(OUTDIR, exist_ok=True)
D = os.path.join(OUTDIR, "wuestenland"); shutil.rmtree(D, ignore_errors=True)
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
    fj["feature_%04d" % (i + 1)] = {"name": nm, "position": [int((tx + w / 2.0) * 128), int((ty + b / 2.0) * 128), 0], "rotation": [int(rot), 0, 0]}
n0 = len(fj)
for j, (tx, ty) in enumerate(oils):
    fj["feature_%04d" % (n0 + j + 1)] = {"name": "OilResource", "position": [tx * 128 + 64, ty * 128 + 64, 0], "rotation": [0, 0, 0]}
json.dump(fj, open(os.path.join(MAPDIR, "feature.json"), "w"), indent=1)
dj = {}; did = 1
for p_, (px, py) in enumerate(P):
    for k in range(4):
        ox = (k % 2) * 2 - 1; oy = (k // 2) * 2 - 1
        dj["droid_%04d" % did] = {"id": did, "position": [int((px + ox * 2) * 128 + 64), int((py + 7 + oy) * 128 + 64), 0], "rotation": [0, 0, 0], "startpos": p_, "template": "ConstructorDroid"}
        did += 1
json.dump(dj, open(os.path.join(MAPDIR, "droid.json"), "w"), indent=1)
json.dump({"structure_%04d" % (i + 1): s for i, s in enumerate(structs)}, open(os.path.join(MAPDIR, "struct.json"), "w"), indent=1)
with open(os.path.join(D, "multiplay", "maps", NAME + ".gam"), "wb") as f:
    f.write(b"game" + struct.pack("<II", 8, 0) + struct.pack("<I", 2) + struct.pack("<IIII", 0, 0, W, H) + b"\0" * 20)
open(os.path.join(D, "Sk-Wuestenland-T1.addon.lev"), "w", newline="\r\n").write(
    '// Testkarte Wuestenland (Mod): offene Wueste, Stadt, Industrie, Berg mit Spiralstrasse\nlevel   Sk-Wuestenland-T1\nplayers 4\ntype    14\ndataset MULTI_CAM_1\ngame    "multiplay/maps/%s.gam"\n' % NAME)
zp = os.path.join(OUTDIR, NAME + ".wz")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
    for root, _d, files in os.walk(D):
        for fn in sorted(files):
            p = os.path.join(root, fn); z.write(p, os.path.relpath(p, D))
print("Karte %dx%d: Objekte %d, Oelquellen %d, Gebaeude %d, Strassenkacheln %d -> %s (%d KB)"
      % (W, H, len(feats), len(oils), len(structs), int(road_tile.sum()), zp, os.path.getsize(zp) // 1024))

# ---------------------------------------------------------------- Vorschau: Bodentexturen (Kachelbilder) + Hoehen-Schattierung + Objekte
TD = "/home/claude/w/tex/texpages/tertilesc1hw-128/"
cache = {}
def tileimg(t):
    key = t & 0xF0FF | (t & 0xC000)
    if key in cache: return cache[key]
    n = t & 0x1FF
    im = Image.open(TD + "tile-%02d.png" % n).convert("RGBA").resize((16, 16))
    r = (t & 0x3000) >> 12
    if t & XF: im = im.transpose(Image.FLIP_LEFT_RIGHT)
    if t & YF: im = im.transpose(Image.FLIP_TOP_BOTTOM)
    if r: im = im.rotate(-90 * r)
    cache[key] = im
    return im
GCOL = {Y_: (196, 160, 92), S_: (186, 160, 116), R_: (150, 98, 72), M_: (120, 82, 60), G_: (90, 104, 56), C_: (140, 140, 136), WA_: (60, 110, 120)}
prev = Image.new("RGBA", (W * 16, H * 16))
gc = np.array([[GCOL[int(v)] for v in row] for row in g[:H, :W]], dtype=np.uint8)
ground = Image.fromarray(gc).resize((W * 16, H * 16), Image.BILINEAR).convert("RGBA")   # weich wie die Engine-Mischung
prev.alpha_composite(ground)
DECALS = {37, 47, 49, 50, 51, 52, 57, 59, 72, 73, 18, 46, 71, 17, 22, 77}
for ty in range(H):
    for tx in range(W):
        t = int(tex[ty, tx]); n = t & 0x1FF
        if n in DECALS: prev.alpha_composite(tileimg(t), (tx * 16, ty * 16))
# Schattierung
ls = np.zeros((H, W))
for ty in range(H):
    for tx in range(W):
        ls[ty, tx] = (h[ty, tx] - h[ty + 1, tx + 1]) * 0.035
shade = Image.fromarray(np.clip(128 + 128 * ls, 0, 255).astype(np.uint8)).resize((W * 16, H * 16), Image.BILINEAR)
px = np.asarray(prev).astype(np.float32); sh = (np.asarray(shade).astype(np.float32) / 128.0)[..., None]
px[..., :3] = np.clip(px[..., :3] * (0.55 + 0.45 * sh), 0, 255)
prev = Image.fromarray(px.astype(np.uint8))
dr = ImageDraw.Draw(prev)
for (nm, tx, ty, w, b, rot) in feats:
    col = (40, 120, 40) if ("tree" in nm or "bush" in nm) else ((90, 90, 90) if "oulder" in nm else (230, 230, 230))
    dr.rectangle((tx * 16 + 2, ty * 16 + 2, (tx + w) * 16 - 3, (ty + b) * 16 - 3), outline=(20, 20, 20), fill=col)
for (tx, ty) in oils:
    dr.ellipse((tx * 16 + 3, ty * 16 + 3, tx * 16 + 13, ty * 16 + 13), fill=(10, 10, 10), outline=(255, 200, 0))
for s in structs:
    x, y = s["position"][0] / 8, s["position"][1] / 8
    dr.rectangle((x - 10, y - 10, x + 10, y + 10), outline=(255, 60, 60), width=3)
for i, (px_, py_) in enumerate(P):
    dr.text((px_ * 16 - 20, (py_ - START_R[i]) * 16), "Start %d" % i, fill=(255, 255, 255))
out = os.path.join(OUTDIR, "wuestenland_vorschau.png")
prev.convert("RGB").resize((W * 8, H * 8), Image.LANCZOS).save(out)
print("Vorschau:", out)
