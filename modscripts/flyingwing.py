"""flyingwing.py OUT - Wunsch 18.11. 00:41: Statt eines Ace-Combat-Nachbaus ein EIGENER Nurfluegel-Bomber ("Nurfluegler, aber vorher zeigen").
Eigener Entwurf "Manta": breiter Nurfluegel mit gepfeilter Vorderkante, Hinterkante in Mantaform (zwei Buchten, spitzes Heck in der Mitte),
flacher Rueckenbuckel mit getoenter Kanzel, zwei eingelassene Lufteinlaesse oben, zwei flache Schubduesen-Schlitze an der Hinterkante
(gluehen), Spielerfarbe als Streifen an der Vorderkante, Plattenfugen, kleine Positionslichter an den Fluegelspitzen.
Ausgabe: components/bodies/modflywing.pie + Texturseite page-1347-wing.png (+ Teamfarbenmaske, Glanzkarte)."""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
os.makedirs(BD, exist_ok=True); os.makedirs(TP, exist_ok=True)
PAGE_NO = 1347
PAGE = "page-%d-wing.png" % PAGE_NO
S = 1024
rng = np.random.default_rng(PAGE_NO)
tex = np.zeros((S, S, 3), np.float32); spec = np.zeros((S, S), np.float32); tcm = np.zeros((S, S), np.uint8)

# Grundriss (Draufsicht, Einheiten des Entwurfs; vorne = -z): halbe Spannweite 130
SPAN = 130.0
def le(x):           # Vorderkante: innen stark gepfeilt, aussen flacher (geknickt, "Manta")
    return -64.0 + 0.95 * x if x < 60.0 else -7.0 + 0.40 * (x - 60.0)
def te(x):           # Hinterkante: spitzes Heck in der Mitte, Bucht, Fluegelspitze
    if x < 52.0: return 50.0 - (50.0 - 16.0) * (x / 52.0) ** 0.9
    return 16.0 + (34.0 - 16.0) * ((x - 52.0) / (SPAN - 52.0)) ** 1.2
def tmax(x):         # groesste Dicke
    return 3.0 + 13.0 * max(0.0, 1 - x / 62.0) ** 1.5 + 2.2 * (1 - x / SPAN)

# ---------------------------------------------------------------- Textur: Oberseite (Draufsicht-Projektion) und Unterseite
U_TOP = (0, 0, 1024, 512); U_BOT = (0, 512, 1024, 1024)
def to_px(x, z, box):
    x0, y0, x1, y1 = box
    return x0 + (x + SPAN) / (2 * SPAN) * (x1 - x0), y0 + (z + 66.0) / 120.0 * (y1 - y0)
base = np.array((96, 101, 108), np.float32)
tex[:] = base * (0.96 + 0.08 * rng.random((S, S, 1)))
tex[512:] *= 0.82                                                               # Unterseite dunkler
spec[:] = 0.45
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
def world(px, py, box):
    x0, y0, x1, y1 = box
    return (px - x0) / (x1 - x0) * 2 * SPAN - SPAN, (py - y0) / (y1 - y0) * 120.0 - 66.0
for box in (U_TOP, U_BOT):
    sl = (slice(box[1], box[3]), slice(box[0], box[2]))
    wx, wz = world(xx[sl], yy[sl], box)
    ax = np.abs(wx)
    lez = np.where(ax < 60.0, -64.0 + 0.95 * ax, -7.0 + 0.40 * (ax - 60.0))
    # Plattenfugen: parallel zur Vorderkante und zur Mitte
    d_le = (wz - lez)
    seam = (np.abs((d_le % 22.0) - 11.0) > 10.4) | (np.abs((ax % 26.0) - 13.0) > 12.5)
    tex[sl][seam] *= 0.72
    # Spielerfarbe: Streifen an der Vorderkante
    band = (d_le > 1.5) & (d_le < 6.0) & (ax > 18)
    tex[sl][band] = (215, 215, 215); tcm[sl][band] = 230
    # Kanten-Abnutzung
    wear = (d_le < 1.5)
    tex[sl][wear] *= 1.25
# Kanzel (getoent, glaenzend) und Lufteinlaesse oben
sl = (slice(U_TOP[1], U_TOP[3]), slice(U_TOP[0], U_TOP[2]))
wx, wz = world(xx[sl], yy[sl], U_TOP)
canopy = ((wx / 9.0) ** 2 + ((wz + 40.0) / 13.0) ** 2) < 1.0
tex[sl][canopy] = (24, 34, 46); spec[sl][canopy] = 1.0
glint = ((wx + 3.0) / 3.0) ** 2 + ((wz + 44.0) / 5.0) ** 2 < 1.0
tex[sl][glint] = (120, 140, 160)
spine = (np.abs(wx) < 2.2) & (wz > -24.0) & (wz < 44.0)                      # Spielerfarben-Streifen auf dem Ruecken
tex[sl][spine] = (215, 215, 215); tcm[sl][spine] = 230
for sx in (-1, 1):
    lamp = ((wx - sx * 124.0) ** 2 + (wz - 12.0) ** 2) < 6.0
    tex[sl][lamp] = (255, 40, 40) if sx < 0 else (40, 255, 80)
# Duesenschlitze (gluehend) – eigene kleine Region
tex[0:8, 0:64] = (255, 150, 60); spec[0:8, 0:64] = 0.2
U_GLOW = (0.0 / S, 64.0 / S, 0.0 / S, 8.0 / S)
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
Image.fromarray(np.clip(spec * 255, 0, 255).astype(np.uint8), "L").convert("RGB").save(os.path.join(TP, "page-%d-wing_sm.png" % PAGE_NO))
Image.fromarray(tcm, "L").save(os.path.join(TP, "page-%d_tcmask.png" % PAGE_NO))   # einkanalig (Engine verlangt 1 oder 4 Kanaele)

# ---------------------------------------------------------------- Netz: Ober- und Unterseite aus Stationen entlang der Spannweite
pts, tris = [], []
def P(p): pts.append(tuple(float(v) for v in p)); return len(pts) - 1
def uv_of(x, z, box):
    px, py = to_px(x, z, box)
    return px / S, py / S
def tri(a, b, c, uva, uvb, uvc, outward):
    A, B, C = (np.array(pts[i]) for i in (a, b, c))
    if np.dot(np.cross(B - A, C - A), outward) < 0:
        a, b, c = a, c, b; uvb, uvc = uvc, uvb
    tris.append(((a, b, c), (uva, uvb, uvc)))

XS = [0.0, 6.0, 12.0, 18.0, 26.0, 34.0, 44.0, 52.0, 62.0, 74.0, 88.0, 102.0, 116.0, 126.0, SPAN]
CS = [0.0, 0.02, 0.06, 0.12, 0.2, 0.3, 0.42, 0.55, 0.68, 0.8, 0.9, 1.0]
def profile(c):      # Dickenverlauf ueber die Flügeltiefe (vorn rund, hinten spitz)
    return 1.48 * (0.2969 * math.sqrt(c) - 0.126 * c - 0.3516 * c * c + 0.2843 * c ** 3 - 0.1036 * c ** 4) / 0.6
def hump(x, c):      # Rueckenbuckel (Kanzel/Triebwerke) nahe der Mitte vorn
    return 5.5 * max(0.0, 1 - (x / 30.0) ** 2) * math.exp(-((c - 0.32) / 0.22) ** 2)
grid_t, grid_b = {}, {}
for side in (-1, 1):
    for i, x in enumerate(XS):
        z0, z1 = le(x), te(x)
        for j, c in enumerate(CS):
            z = z0 + (z1 - z0) * c
            t = tmax(x) * profile(c)
            yt = 0.62 * t + hump(x, c); yb = -0.38 * t
            grid_t[(side, i, j)] = (P((side * x, yt, z)), side * x, z)
            grid_b[(side, i, j)] = (P((side * x, yb, z)), side * x, z)
for side in (-1, 1):
    for i in range(len(XS) - 1):
        for j in range(len(CS) - 1):
            for grid, box, up in ((grid_t, U_TOP, 1.0), (grid_b, U_BOT, -1.0)):
                q = [grid[(side, i, j)], grid[(side, i + 1, j)], grid[(side, i + 1, j + 1)], grid[(side, i, j + 1)]]
                uvs = [uv_of(g[1], g[2], box) for g in q]
                o = np.array((0, up, 0))
                tri(q[0][0], q[1][0], q[2][0], uvs[0], uvs[1], uvs[2], o)
                tri(q[0][0], q[2][0], q[3][0], uvs[0], uvs[2], uvs[3], o)
    # Fluegelspitze schliessen
    i = len(XS) - 1
    for j in range(len(CS) - 1):
        a, b = grid_t[(side, i, j)], grid_t[(side, i, j + 1)]; c_, d = grid_b[(side, i, j + 1)], grid_b[(side, i, j)]
        uvs = [uv_of(g[1], g[2], U_TOP) for g in (a, b, c_, d)]
        o = np.array((side, 0, 0.0))
        tri(a[0], b[0], c_[0], uvs[0], uvs[1], uvs[2], o); tri(a[0], c_[0], d[0], uvs[0], uvs[2], uvs[3], o)
# Schubduesen: flache gluehende Schlitze an der Hinterkante nahe der Mitte
for sx in (-1, 1):
    x0, x1 = 10.0, 30.0
    za, zb = te(x0) - 1.0, te(x1) - 1.0
    q = [P((sx * x0, 2.6, za)), P((sx * x1, 2.0, zb)), P((sx * x1, -0.6, zb)), P((sx * x0, -0.8, za))]
    g0, g1, h0, h1 = U_GLOW
    uv = [(g0, h0), (g1, h0), (g1, h1), (g0, h1)]
    o = np.array((0, 0, 1.0))
    tri(q[0], q[1], q[2], uv[0], uv[1], uv[2], o); tri(q[0], q[2], q[3], uv[0], uv[2], uv[3], o)

# Triebwerksgondeln oben (flach-elliptisch, vorn dunkler Einlass, hinten gluehende Duese)
tex[8:16, 0:64] = (14, 14, 16); U_INTAKE = (0.0, 64.0 / S, 8.0 / S, 16.0 / S)
def surf_top(x, z):
    """Hoehe der Oberseite an (x, z) (fuer das Aufsetzen der Gondeln)"""
    ax = abs(x); z0, z1 = le(ax), te(ax)
    c = min(1.0, max(0.0, (z - z0) / max(1e-3, z1 - z0)))
    return 0.62 * tmax(ax) * profile(c) + hump(ax, c)
NAC_X, NAC_Z0, NAC_Z1 = 21.0, -30.0, 30.0
for sx in (-1, 1):
    xs = sx * NAC_X
    rings = []
    for t in (0.0, 0.06, 0.16, 0.35, 0.6, 0.82, 0.94, 1.0):
        z = NAC_Z0 + (NAC_Z1 - NAC_Z0) * t
        w = 6.5 * (0.72 + 0.28 * math.sin(math.pi * min(1.0, t * 1.15)) if t < 0.95 else 0.8)
        h = 4.2 * (0.7 + 0.3 * math.sin(math.pi * min(1.0, t * 1.1)))
        base = surf_top(xs, z) - 1.0
        ring = []
        for k in range(12):
            a = math.pi * k / 11.0                     # obere Halbschale (0..180 Grad), unten im Fluegel versenkt
            ring.append(P((xs + w * math.cos(a), base + h * math.sin(a) + 1.0, z)))
        rings.append((ring, z))
    for (r0, z0), (r1, z1_) in zip(rings[:-1], rings[1:]):
        for k in range(11):
            a = math.pi * (k + 0.5) / 11.0
            q = [r0[k], r0[k + 1], r1[k + 1], r1[k]]
            uvs = [uv_of(pts[i][0], pts[i][2], U_TOP) for i in q]
            o = np.array((math.cos(a), math.sin(a), 0.0))
            tri(q[0], q[1], q[2], uvs[0], uvs[1], uvs[2], o); tri(q[0], q[2], q[3], uvs[0], uvs[2], uvs[3], o)
    for (ring, z), reg, o in ((rings[0], U_INTAKE, np.array((0, 0, -1.0))), (rings[-1], U_GLOW, np.array((0, 0, 1.0)))):
        cpt = P((xs, sum(pts[i][1] for i in ring) / len(ring), z))
        g0, g1, h0, h1 = reg
        for k in range(11):
            tri(cpt, ring[k], ring[k + 1], ((g0 + g1) / 2, (h0 + h1) / 2), (g0, h1), (g1, h1), o)
# Seitenflossen an den Fluegelspitzen (nach aussen geneigt) - eigenes Merkmal des Entwurfs
for sx in (-1, 1):
    x0 = SPAN - 3.0
    zr0, zr1 = te(x0) - 16.0, te(x0) - 1.0
    cant = math.radians(22.0)
    hgt = 15.0
    tip = np.array((sx * (x0 + hgt * math.sin(cant)), hgt * math.cos(cant), 0.0))
    q = [P((sx * x0, 1.0, zr0)), P((sx * x0, 1.0, zr1)), P((tip[0], tip[1], zr1 + 3.0)), P((tip[0], tip[1], zr0 + 8.0))]
    uvs = [uv_of(pts[i][0], pts[i][2], U_TOP) for i in q]
    for o in (np.array((sx * math.cos(cant), -sx * math.sin(cant) * 0 + 0.0, 0.0)), np.array((-sx * math.cos(cant), 0.0, 0.0))):
        if o[0] * sx > 0:
            tri(q[0], q[1], q[2], uvs[0], uvs[1], uvs[2], o); tri(q[0], q[2], q[3], uvs[0], uvs[2], uvs[3], o)
        else:
            tri(q[0], q[2], q[1], uvs[0], uvs[2], uvs[1], o); tri(q[0], q[3], q[2], uvs[0], uvs[3], uvs[2], o)

SCALE = float(os.environ.get("WING_SCALE", "0.42"))     # Spielgroesse (Mod: halbe Bauteile) - Spannweite etwa 110
out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "SPECULARMAP 0 page-%d-wing_sm.png" % PAGE_NO, "LEVELS 1", "LEVEL 1",
       "POINTS %d" % len(pts)] + ["\t%.3f %.3f %.3f" % (x * SCALE, y * SCALE, z * SCALE) for x, y, z in pts]
out.append("POLYGONS %d" % len(tris))
for (a, b, c), uvs in tris:
    out.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % uv for uv in uvs)))
# Anschluesse (x tiefe hoehe): 0-4 wie bei Bodenrumpfen (oben Mitte, unbenutzt); ab 5 die Senkrechtstarter-Waffen unter den Fluegeln
# (Engine: VTOL_CONNECTOR_START 5) - zwei Bombenschaechte links/rechts der Mitte
# Die Engine liest Anschluesse als GANZE Zahlen. Bombengestell (trmvtlhe, ~45 breit, haengt von -2,5 bis +3) unter dem Fluegel:
# Mitte bei +-57 Entwurfseinheiten (~ +-24), Hoehe -7 (~ -3) -> haengt unter der Unterseite, Tiefe -8 (~ -3) mittig unter der Fluegeltiefe.
out.append("CONNECTORS 7")
for _ in range(5):
    out.append("\t0 %d %d" % (round(-4.0 * SCALE), round(6.0 * SCALE)))
for sx in (-1.0, 1.0):
    out.append("\t%d %d %d" % (round(sx * 57.0 * SCALE), round(-8.0 * SCALE), round(-7.0 * SCALE)))
open(os.path.join(BD, "modflywing.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
print("Nurfluegler 'Manta': components/bodies/modflywing.pie (%d Punkte, %d Dreiecke), Textur %s" % (len(pts), len(tris), PAGE))
