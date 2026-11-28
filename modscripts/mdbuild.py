"""mdbuild.py OUT [--preview DIR] - (Wunsch 28.11. 21:49) grosse Mayday-Gebaeude nach den Sprites der Gruppe g64 (128 x 128, nur zum
Abmessen, nichts davon im Paket). Projektion wie die Betonmauer; Anker der 128er-Bilder: Mitte des 2x2-Felds bei (64, 96).
 - Silberne Baracke (g64 18; Truemmer 19/20): Wellblech-Bogenhalle 1.37 breit, 2.0 lang, Seitenwaende 0.55 + Bogen 0.36 (Umriss-
   Vergleich 0.89), Giebel vorn mit Doppeltor (Kreuzstreben) und Lueftungsfenster, an der rechten Langseite das offene Hallentor
   (schwarz), hinten drei weisse Schlote mit schwarzen Ringen und ein Anbau. Bauwerk A0MaydayBarracks = Werte der Kaserne, 2 x 2.
Eigene Texturseite je Gebaeude."""
import sys, os, json, math, re
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mdlib as L

OUT = sys.argv[1]
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None


def cylinder(M, uv, cx, cz, r, h0, h1, mat, top=None, n=10, v0=0.0, v1=1.0):
    pts = [(cx + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)]
    for k in range(n):
        a, b = pts[k], pts[(k + 1) % n]
        M.quad((*a, h0), (*b, h0), (*b, h1), (*a, h1), uv(mat, k / n, v1), uv(mat, (k + 1) / n, v1), uv(mat, (k + 1) / n, v0), uv(mat, k / n, v0),
               out=((a[0] + b[0]) / 2 - cx, (a[1] + b[1]) / 2 - cz, 0))
    tm = top or mat
    for k in range(1, n - 1):
        M.tri((*pts[0], h1), (*pts[k], h1), (*pts[k + 1], h1), uv(tm, 0.5, 0.5), uv(tm, 0.5, 0.5), uv(tm, 0.5, 0.5), out=(0, 0, 1))


def box(M, uv, x0, x1, z0, z1, h0, h1, mat, top=None, umax=1.0):
    c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        M.quad((*a, h0), (*b, h0), (*b, h1), (*a, h1), uv(mat, 0, 1), uv(mat, umax, 1), uv(mat, umax, 0), uv(mat, 0, 0),
               out=((a[0] + b[0]) / 2 - (x0 + x1) / 2, (a[1] + b[1]) / 2 - (z0 + z1) / 2, 0))
    tm = top or mat
    M.quad(*[(*q, h1) for q in c], uv(tm, 0, 0), uv(tm, 1, 0), uv(tm, 1, 1), uv(tm, 0, 1), out=(0, 0, 1))


def face_poly(M, uv, poly3, mat, uvf, out):
    """ebenes Vieleck (Liste 3D-Punkte), uvf(p) -> (u, v)"""
    # Projektion fuer das Ohrenschneiden: die zwei Achsen mit der groessten Ausdehnung
    P = np.array(poly3); rng = P.max(0) - P.min(0); ax = np.argsort(rng)[-2:]
    pts2 = [(p[ax[0]], p[ax[1]]) for p in poly3]
    for a, b, c in L.earclip(pts2):
        M.tri(poly3[a], poly3[b], poly3[c], uv(mat, *uvf(poly3[a])), uv(mat, *uvf(poly3[b])), uv(mat, *uvf(poly3[c])), out=out)


# ================================================================ silberne Baracke (g64 18)
BAR_PAGE = "page-1433-mdbarracks.png"
BAR_NAME, BAR_ID = "mdbarracks.pie", "A0MaydayBarracks"
BAR_AT = L.Atlas(1024, 1024, {
    "roof": (0, 0, 1024, 384),          # Wellblech (Rippen quer zur Halle), u um den Bogen, v entlang der Halle
    "gable": (0, 384, 512, 256),         # vorderer Giebel mit Doppeltor und Fenster
    "gable2": (512, 384, 512, 256),      # hinterer Giebel
    "wall": (0, 640, 512, 128),          # Seitenwand (Blech)
    "dark": (512, 640, 128, 128),        # offenes Hallentor (innen dunkel)
    "chim": (640, 640, 128, 256),        # Schlot: weiss mit schwarzen Ringen
    "chimtop": (768, 640, 64, 64),
    "annex": (0, 768, 512, 128), "annexroof": (512, 768, 128, 128), "soot": (0, 896, 512, 128),
})
HB = dict(W=1.37, Lg=2.0, hs=0.55, ha=0.355, ox=-0.30)       # Umriss-Vergleich mit Sprite 18 (0.89; hohe Seitenwaende wie das Tor im Sprite)


def hangar_prof(n=14):
    W, hs, ha = HB["W"], HB["hs"], HB["ha"]
    pr = [(-W / 2, 0.0), (-W / 2, hs)]
    for k in range(1, n):
        a = math.pi * k / n
        pr.append((-W / 2 * math.cos(a), hs + ha * math.sin(a)))
    pr += [(W / 2, hs), (W / 2, 0.0)]
    return pr


def barracks_mesh():
    uv = BAR_AT.uv; M = L.Mesh()
    pr = hangar_prof(); ox = HB["ox"]; Lg = HB["Lg"]; W = HB["W"]
    per = [0.0]
    for i in range(len(pr) - 1): per.append(per[-1] + math.hypot(pr[i + 1][0] - pr[i][0], pr[i + 1][1] - pr[i][1]))
    zs = [-Lg / 2, -0.80, 0.36, Lg / 2]                          # Mittelstueck: offenes Tor an der rechten Langseite (+x)
    for j in range(3):
        z0, z1 = zs[j], zs[j + 1]
        for i in range(len(pr) - 1):
            (x0, h0), (x1, h1) = pr[i], pr[i + 1]
            wallseg = i == 0 or i == len(pr) - 2
            if wallseg:
                mat = "dark" if (j == 1 and x0 > 0) else "wall"
                u0, u1 = (z0 + Lg / 2) / Lg, (z1 + Lg / 2) / Lg
                ta, tb, tc, td = uv(mat, u0, 1 - h0 / HB["hs"]), uv(mat, u0, 1 - h1 / HB["hs"]), uv(mat, u1, 1 - h1 / HB["hs"]), uv(mat, u1, 1 - h0 / HB["hs"])
            else:
                u0, u1 = (per[i] - per[1]) / (per[-2] - per[1]), (per[i + 1] - per[1]) / (per[-2] - per[1])
                v0, v1 = (z0 + Lg / 2) / Lg, (z1 + Lg / 2) / Lg
                ta, tb, tc, td = uv("roof", u0, v0), uv("roof", u1, v0), uv("roof", u1, v1), uv("roof", u0, v1)
            M.quad((ox + x0, z0, h0), (ox + x1, z0, h1), (ox + x1, z1, h1), (ox + x0, z1, h0), ta, tb, tc, td,
                   out=((x0 + x1) / 2, 0, (h0 + h1) / 2 - HB["hs"] * 0.6))
    # Dachrand: kleiner Ueberstand ueber den Seitenwaenden (Traufe)
    for sx in (-1, 1):
        x = ox + sx * (W / 2 + 0.03); h = HB["hs"]
        M.quad((x, -Lg / 2, h), (x, Lg / 2, h), (ox + sx * W / 2, Lg / 2, h + 0.02), (ox + sx * W / 2, -Lg / 2, h + 0.02),
               uv("roof", 0, 0), uv("roof", 0, 1), uv("roof", 0.02, 1), uv("roof", 0.02, 0), out=(sx, 0, 0.5))
        M.quad((x, -Lg / 2, h), (x, Lg / 2, h), (x, Lg / 2, h - 0.02), (x, -Lg / 2, h - 0.02),
               uv("wall", 0, 0), uv("wall", 1, 0), uv("wall", 1, 0.05), uv("wall", 0, 0.05), out=(sx, 0, 0))
    # Giebel
    Htot = HB["hs"] + HB["ha"]
    for zz, s, mat in ((-Lg / 2, -1, "gable"), (Lg / 2, 1, "gable2")):
        poly = [(ox + x, zz, h) for x, h in pr]
        face_poly(M, uv, poly, mat, lambda p: ((p[0] - ox + W / 2) / W if s < 0 else (ox + W / 2 - p[0]) / W, 1 - p[2] / Htot), out=(0, s, 0))
    # drei Schlote (weiss, schwarze Ringe) hinten rechts, Anbau dahinter
    for cx, cz, r, h in ((0.28, 0.53, 0.080, 1.86), (0.09, 0.60, 0.072, 1.48), (0.47, 0.53, 0.070, 1.35)):
        cylinder(M, uv, cx, cz, r, 0.0, h, "chim", "chimtop", n=10, v0=0.0, v1=min(1.0, h / 1.9))
    ax0, ax1, az0, az1, ah, ar = 0.30, 0.64, 0.66, 1.0, 0.62, 0.80
    c = [(ax0, az0), (ax1, az0), (ax1, az1), (ax0, az1)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        M.quad((*a, 0), (*b, 0), (*b, ah), (*a, ah), uv("annex", 0, 1), uv("annex", 1, 1), uv("annex", 1, 0), uv("annex", 0, 0),
               out=((a[0] + b[0]) / 2 - (ax0 + ax1) / 2, (a[1] + b[1]) / 2 - (az0 + az1) / 2, 0))
    xm = (ax0 + ax1) / 2
    for zz, s in ((az0, -1), (az1, 1)):
        M.tri((ax0, zz, ah), (ax1, zz, ah), (xm, zz, ar), uv("annex", 0, 0.3), uv("annex", 1, 0.3), uv("annex", 0.5, 0), out=(0, s, 0))
    M.quad((ax0 - 0.02, az0 - 0.02, ah - 0.01), (xm, az0 - 0.02, ar), (xm, az1 + 0.02, ar), (ax0 - 0.02, az1 + 0.02, ah - 0.01),
           uv("annexroof", 0, 0), uv("annexroof", 1, 0), uv("annexroof", 1, 1), uv("annexroof", 0, 1), out=(-1, 0, 1))
    M.quad((ax1 + 0.02, az0 - 0.02, ah - 0.01), (xm, az0 - 0.02, ar), (xm, az1 + 0.02, ar), (ax1 + 0.02, az1 + 0.02, ah - 0.01),
           uv("annexroof", 0, 0), uv("annexroof", 1, 0), uv("annexroof", 1, 1), uv("annexroof", 0, 1), out=(1, 0, 1))
    return M


def barracks_texture():
    A = BAR_AT; T = np.zeros((A.h, A.w, 3), float); T[:] = (128, 126, 124)
    # Wellblech: Rippen quer (entlang u = um den Bogen laufen sie als Linien quer zur Hallenachse -> Streifen in v)
    h, w = A.reg["roof"][3], A.reg["roof"][2]
    r = L.surface(h, w, (214, 216, 224), 501, mott=0.12, grain=0.10)
    yy, xx = np.mgrid[0:h, 0:w]
    rib = np.sin(yy / h * 2 * np.pi * 40)                       # 40 Rippen auf 2 Kacheln
    r *= (1.0 + 0.16 * rib)[..., None]
    top = np.exp(-((xx / w - 0.5) / 0.22) ** 2)                   # Scheitel blaeulich glaenzend wie im Sprite
    r = r * (1 - 0.25 * top[..., None]) + np.array([200, 214, 240.0]) * 0.25 * top[..., None]
    A.put(T, "roof", r)
    # Giebel vorn: rosa-grauer Beton, Doppeltor mit Kreuzstreben, kleines Fenster oben links, Kantenpfeiler
    h, w = A.reg["gable"][3], A.reg["gable"][2]
    g = L.surface(h, w, (196, 182, 178), 511, mott=0.18, grain=0.16)
    yy, xx = np.mgrid[0:h, 0:w]; u = xx / w; v = yy / h
    g[(u < 0.04) | (u > 0.96)] *= 0.85
    door = (u > 0.13) & (u < 0.69) & (v > 0.40)
    g[door] = np.array([78, 76, 76.0]) * (1 + 0.1 * L.pfbm(h, w, 512)[door])[:, None]
    fr = door & ((np.abs(u - 0.13) < 0.02) | (np.abs(u - 0.69) < 0.02) | (np.abs(u - 0.41) < 0.012) | (np.abs(v - 0.40) < 0.025))
    g[fr] = (150, 146, 144)
    for (a0, a1) in ((0.13, 0.41), (0.41, 0.69)):                 # Kreuzstreben je Torfluegel
        uu = (u - a0) / (a1 - a0); vv = (v - 0.40) / 0.60
        cr = door & (uu >= 0) & (uu <= 1) & ((np.abs(uu - vv) < 0.05) | (np.abs(uu - (1 - vv)) < 0.05))
        g[cr] = (150, 146, 144)
    g[(np.abs(u - 0.33) < 0.014) & (np.abs(v - 0.66) < 0.022)] = (230, 60, 40)   # rotes Licht
    win = (u > 0.10) & (u < 0.24) & (v > 0.22) & (v < 0.32)
    g[win] = (40, 40, 44); g[win & (np.abs(u - 0.17) < 0.01)] = (150, 146, 144)
    A.put(T, "gable", g)
    A.put(T, "gable2", L.surface(256, 512, (180, 168, 164), 513, mott=0.18))
    A.put(T, "wall", L.surface(128, 512, (176, 176, 180), 514, mott=0.14))
    A.put(T, "dark", L.surface(128, 128, (14, 14, 16), 515, mott=0.3))
    h, w = A.reg["chim"][3], A.reg["chim"][2]
    ch = L.surface(h, w, (236, 236, 236), 516, mott=0.08)
    yy, xx = np.mgrid[0:h, 0:w]
    for vb in (0.10, 0.32, 0.55, 0.78):
        ch[np.abs(yy / h - vb) < 0.012] = (20, 20, 22)
    A.put(T, "chim", ch)
    A.put(T, "chimtop", np.ones((64, 64, 3)) * 30)
    A.put(T, "annex", L.surface(128, 512, (150, 146, 144), 517, mott=0.16))
    A.put(T, "annexroof", L.surface(128, 128, (120, 120, 126), 518, mott=0.14))
    x0_, y0_, w_, h_ = A.reg["soot"]; A.put(T, "soot", L.soot(h_, w_, 990 + y0_))
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ================================================================ Aussichtsturm (g64 3; Truemmer 4/5)
# 1 x 1 Feld (die vier Fuesse stehen auf den Kachelecken; im 128er-Bild liegt die Kachelmitte bei (60.8, 104)). Mittelschaft 0.31
# breit (Backstein-Verkleidung, auf der Schattenseite Kreuzverband), vier graue Gitterbeine mit Querstreben von den Fundamenten zur
# Plattform in 2.0 Hoehe (0.75 breit, Gelaender, rote Lampen an den Ecken), darauf die Kanzel mit Fenstern und Antenne.
TOW_PAGE = "page-1434-mdtower.png"
TOW_NAME, TOW_ID = "mdlookout.pie", "A0MaydayLookout"
TOW_AT = L.Atlas(512, 512, {
    "shaft": (0, 0, 128, 512), "shaftd": (128, 0, 128, 512), "steel": (256, 0, 64, 64), "plat": (256, 64, 128, 128),
    "cabin": (320, 0, 192, 64), "cabtop": (384, 64, 64, 64), "red": (448, 64, 32, 32), "white": (480, 64, 32, 32), "foot": (256, 192, 64, 64),
    "door": (320, 192, 32, 64), "soot": (256, 256, 256, 256),
})
TW = dict(shaft=0.165, top=1.9, leg0=0.47, leg1=0.30, plat=0.33)


def beam(M, uv, p, q, r, mat):
    p, q = np.array(p, float), np.array(q, float); d = q - p; d /= np.linalg.norm(d)
    a = np.cross(d, [0, 0, 1.0])
    if np.linalg.norm(a) < 1e-6: a = np.array([1.0, 0, 0])
    a /= np.linalg.norm(a); b = np.cross(d, a)
    cs = [a * r + b * r, -a * r + b * r, -a * r - b * r, a * r - b * r]
    for k in range(4):
        c0, c1 = cs[k], cs[(k + 1) % 4]
        M.quad(tuple(p + c0), tuple(p + c1), tuple(q + c1), tuple(q + c0), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0), out=tuple((c0 + c1) / 2))


def lookout_mesh():
    uv = TOW_AT.uv; M = L.Mesh(); s = TW["shaft"]; H = TW["top"]
    # Schaft: Lichtseiten Backstein, Schattenseiten (+x, +z) mit Kreuzverband
    c = [(-s, -s), (s, -s), (s, s), (-s, s)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        nx, nz = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
        mat = "shaftd" if (nx > 0 or nz > 0) else "shaft"
        M.quad((*a, 0), (*b, 0), (*b, H), (*a, H), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0), out=(nx, nz, 0))
    M.quad((-s * 0.55, -s - 0.003, 0.0), (s * 0.55, -s - 0.003, 0.0), (s * 0.55, -s - 0.003, 0.24), (-s * 0.55, -s - 0.003, 0.24),
           uv("door", 0, 1), uv("door", 1, 1), uv("door", 1, 0), uv("door", 0, 0), out=(0, -1, 0))
    # Beine, Fundamente, Querstreben
    l0, l1 = TW["leg0"], TW["leg1"]; hp = H - 0.04
    feet = [(-l0, -l0), (l0, -l0), (l0, l0), (-l0, l0)]
    tops = [(-l1, -l1), (l1, -l1), (l1, l1), (-l1, l1)]
    for (fx, fz), (tx, tz) in zip(feet, tops):
        box(M, uv, fx - 0.09, fx + 0.09, fz - 0.09, fz + 0.09, 0.0, 0.07, "foot")
        beam(M, uv, (fx, fz, 0.07), (tx, tz, hp), 0.022, "steel")
    def legp(k, t): return np.array([feet[k][0] + (tops[k][0] - feet[k][0]) * t, feet[k][1] + (tops[k][1] - feet[k][1]) * t, 0.07 + (hp - 0.07) * t])
    levels = [0.0, 0.33, 0.66, 0.97]
    for k in range(4):
        k2 = (k + 1) % 4
        for t in levels[1:]:
            beam(M, uv, legp(k, t), legp(k2, t), 0.012, "steel")
        for t0, t1 in zip(levels[:-1], levels[1:]):
            beam(M, uv, legp(k, t0), legp(k2, t1), 0.009, "steel"); beam(M, uv, legp(k2, t0), legp(k, t1), 0.009, "steel")
    # Plattform mit Gelaender und roten Lampen
    pl = TW["plat"]
    box(M, uv, -pl, pl, -pl, pl, H - 0.05, H + 0.02, "plat")
    for k in range(4):
        a, b = (-pl, -pl), (pl, -pl)
        corners = [(-pl, -pl), (pl, -pl), (pl, pl), (-pl, pl)]
        p0, p1 = corners[k], corners[(k + 1) % 4]
        beam(M, uv, (*p0, H + 0.10), (*p1, H + 0.10), 0.008, "steel")
        beam(M, uv, (*p0, H + 0.02), (*p0, H + 0.10), 0.008, "steel")
        box(M, uv, p0[0] - 0.025, p0[0] + 0.025, p0[1] - 0.025, p0[1] + 0.025, H + 0.10, H + 0.15, "red")
    # Kanzel: Hauptkasten + kleiner Vorbau, Fenster rundum, Antenne hinten rechts, weisser Aufsatz
    box(M, uv, -0.17, 0.13, -0.05, 0.25, H + 0.02, H + 0.44, "cabin", "cabtop")
    box(M, uv, -0.24, -0.02, -0.25, -0.05, H + 0.02, H + 0.36, "cabin", "cabtop")
    beam(M, uv, (0.24, 0.24, H + 0.02), (0.24, 0.24, H + 0.55), 0.008, "steel")
    box(M, uv, -0.06, 0.02, 0.06, 0.14, H + 0.38, H + 0.47, "white")
    return M


def lookout_texture():
    A = TOW_AT; T = np.zeros((A.h, A.w, 3), float); T[:] = (110, 104, 96)
    h, w = 512, 128
    br = L.surface(h, w, (222, 188, 130), 601, mott=0.30, grain=0.30)       # Backstein hell, fleckig (Sprite: gelb-rot gesprenkelt)
    yy, xx = np.mgrid[0:h, 0:w]
    br[(yy % 12) < 2] *= 0.75
    br[((xx + (yy // 12 % 2) * 16) % 32) < 2] *= 0.8
    A.put(T, "shaft", br)
    bd = L.surface(h, w, (196, 130, 72), 602, mott=0.25, grain=0.25)        # Schattenseite orange mit Kreuzverband
    ph = (yy + xx) % 128; ph2 = (yy - xx) % 128
    bd[(ph < 10) | (ph2 < 10)] = (238, 196, 110)
    A.put(T, "shaftd", bd)
    A.put(T, "steel", L.surface(64, 64, (150, 150, 156), 603, mott=0.1))
    A.put(T, "plat", L.surface(128, 128, (130, 104, 84), 604, mott=0.2))
    h, w = 64, 192
    cb = L.surface(h, w, (150, 160, 170), 605, mott=0.12)
    yy, xx = np.mgrid[0:h, 0:w]
    win = (yy > 8) & (yy < 50) & ((xx % 48) > 4) & ((xx % 48) < 44)
    cb[win] = (24, 34, 60); cb[win & (((xx + yy) % 24) < 5)] = (90, 130, 200)   # Glas mit blauen Spiegelungen
    A.put(T, "cabin", cb)
    A.put(T, "cabtop", L.surface(64, 64, (120, 124, 130), 606, mott=0.12))
    A.put(T, "red", np.ones((32, 32, 3)) * np.array([255, 60, 30.0]))
    A.put(T, "white", np.ones((32, 32, 3)) * 235)
    A.put(T, "foot", L.surface(64, 64, (96, 60, 40), 607, mott=0.2))
    A.put(T, "door", np.ones((64, 32, 3)) * 30)
    x0_, y0_, w_, h_ = A.reg["soot"]; A.put(T, "soot", L.soot(h_, w_, 990 + y0_))
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ================================================================ Kran (g64 21; Truemmer 22/23)
# Portalkran: vier Gitterbeine auf Radkaesten (Fuesse ueber 1.1 x 1.5 Felder), oben die Plattform in 1.16 Hoehe; darauf dreht sich
# das Oberteil (Maschinenhaus mit dunklen Fenstern, A-Bock mit Abspannung, Gitter-Ausleger 1.25 lang, Haken an zwei Seilen, rote
# Lampen) - in WZ als drehender Sensor-Turm wie der Scav-Kran (Engine: Kran-Bonus fuer alle Bauwerke "A0BaBaCrane*").
CR_PAGE = "page-1435-mdcrane.png"
CR_NAME, CR_JIB, CR_MOUNT, CR_ID, CR_SENSOR = "mdcrane.pie", "mdcranejib.pie", "mdcranemount.pie", "A0BaBaCraneMD", "MaydayCraneSensor"
CR_AT = L.Atlas(512, 512, {
    "steel": (0, 0, 64, 64), "steeld": (64, 0, 64, 64), "bogie": (128, 0, 64, 64), "plat": (192, 0, 128, 64),
    "house": (0, 64, 256, 128), "houset": (256, 64, 128, 128), "hook": (384, 64, 64, 64), "red": (448, 64, 32, 32), "white": (480, 64, 32, 32),
    "cable": (448, 96, 32, 32), "soot": (0, 256, 256, 256),
})
CR = dict(fx=0.55, fz=0.76, top=1.16, px=0.28, pz=0.30)


def crane_base_mesh():
    uv = CR_AT.uv; M = L.Mesh(); fx, fz, top, px, pz = (CR[k] for k in ("fx", "fz", "top", "px", "pz"))
    feet = [(-fx, -fz), (fx, -fz), (fx, fz), (-fx, fz)]; tops = [(-px, -pz), (px, -pz), (px, pz), (-px, pz)]
    for (a, b), (c, d) in zip(feet, tops):
        box(M, uv, a - 0.10, a + 0.10, b - 0.13, b + 0.13, 0.0, 0.10, "bogie")             # Radkasten
        # Bein als zwei Holme mit Zickzack-Streben (Gitter)
        for o in (-0.035, 0.035):
            beam(M, uv, (a + o, b, 0.10), (c + o * 0.6, d, top), 0.014, "steel")
        n = 7
        for k in range(n):
            t0, t1 = k / n, (k + 1) / n
            p0 = (a + (c - a) * t0 - 0.035 * (1 - 0.4 * t0) * (1 if k % 2 else -1), b + (d - b) * t0, 0.10 + (top - 0.10) * t0)
            p1 = (a + (c - a) * t1 + 0.035 * (1 - 0.4 * t1) * (1 if k % 2 else -1), b + (d - b) * t1, 0.10 + (top - 0.10) * t1)
            beam(M, uv, p0, p1, 0.008, "steel")
    # Querverbaende zwischen den Beinen (halbe Hoehe) und die Plattform
    def legp(k, t): return (feet[k][0] + (tops[k][0] - feet[k][0]) * t, feet[k][1] + (tops[k][1] - feet[k][1]) * t, 0.10 + (top - 0.10) * t)
    for k in range(4):
        beam(M, uv, legp(k, 0.55), legp((k + 1) % 4, 0.55), 0.011, "steel")
    box(M, uv, -px - 0.06, px + 0.06, -pz - 0.06, pz + 0.06, top - 0.06, top, "plat")
    return M


def crane_jib_mesh():
    """drehendes Oberteil, Ursprung = Drehkranz auf der Plattform; Ausleger zeigt nach +x"""
    uv = CR_AT.uv; M = L.Mesh()
    box(M, uv, -0.34, 0.18, -0.28, 0.26, 0.0, 0.40, "house", "houset")                       # Maschinenhaus (breit wie im Sprite)
    box(M, uv, -0.30, -0.06, -0.20, 0.06, 0.40, 0.58, "house", "houset")                       # Aufbau (Kabine)
    cylinder(M, uv, -0.02, 0.10, 0.13, 0.40, 0.62, "house", "houset", n=12)                   # runder Aufsatz (wie im Sprite)
    cylinder(M, uv, -0.24, 0.16, 0.10, 0.30, 0.52, "house", "houset", n=12)
    # A-Bock ueber dem Haus, Abspannseile zur Auslegerspitze
    apex = (-0.18, 0.0, 0.92)
    for zz in (-0.16, 0.16):
        beam(M, uv, (-0.30, zz, 0.46), apex, 0.012, "steel"); beam(M, uv, (0.05, zz, 0.46), apex, 0.012, "steel")
    tip = (1.30, 0.0, 0.42)
    beam(M, uv, apex, tip, 0.007, "cable")
    # Gitter-Ausleger: drei Gurte (dreieckiger Querschnitt) mit Zickzack
    root = 0.10
    chords = [((root, -0.09, 0.20), (tip[0], -0.03, tip[2] - 0.04)), ((root, 0.09, 0.20), (tip[0], 0.03, tip[2] - 0.04)), ((root, 0.0, 0.40), (tip[0], 0.0, tip[2] + 0.03))]
    for a, b in chords: beam(M, uv, a, b, 0.013, "steel")
    n = 10
    def ch(i, t): a, b = chords[i]; return tuple(np.array(a) + (np.array(b) - np.array(a)) * t)
    for k in range(n):
        t0, t1 = k / n, (k + 1) / n
        for i, j in ((0, 1), (0, 2), (1, 2)):
            beam(M, uv, ch(i, t0), ch(j, t1), 0.006, "steel")
    box(M, uv, tip[0] - 0.06, tip[0] + 0.08, -0.06, 0.06, tip[2] - 0.08, tip[2] + 0.06, "house", "houset")   # Rollenkopf
    box(M, uv, tip[0] + 0.08, tip[0] + 0.12, -0.03, 0.03, tip[2] - 0.02, tip[2] + 0.04, "white")
    box(M, uv, tip[0] - 0.02, tip[0] + 0.03, 0.06, 0.11, tip[2] - 0.12, tip[2] - 0.07, "red")
    box(M, uv, tip[0] - 0.02, tip[0] + 0.03, -0.11, -0.06, tip[2] - 0.22, tip[2] - 0.17, "red")
    # zwei Seile und der gelb-schwarze Hakenblock
    hy = -0.55
    for zz in (-0.03, 0.03):
        beam(M, uv, (tip[0], zz, tip[2] - 0.08), (tip[0], zz, hy + 0.1), 0.008, "cable")
    box(M, uv, tip[0] - 0.045, tip[0] + 0.045, -0.05, 0.05, hy, hy + 0.12, "hook")
    beam(M, uv, (tip[0], 0.0, hy), (tip[0] + 0.03, 0.0, hy - 0.09), 0.01, "steeld")
    return M


def crane_mount_mesh():
    uv = CR_AT.uv; M = L.Mesh()
    cylinder(M, uv, 0.0, 0.0, 0.22, 0.0, 0.04, "steeld", "steel", n=12)
    return M


def crane_texture():
    A = CR_AT; T = np.zeros((A.h, A.w, 3), float); T[:] = (110, 106, 100)
    A.put(T, "steel", L.surface(64, 64, (170, 150, 140), 701, mott=0.15))     # rostig-rosa Gitter wie im Sprite
    A.put(T, "steeld", L.surface(64, 64, (70, 70, 74), 702, mott=0.15))
    A.put(T, "bogie", L.surface(64, 64, (150, 140, 136), 703, mott=0.2))
    A.put(T, "plat", L.surface(64, 128, (120, 116, 110), 704, mott=0.2))
    h, w = 128, 256
    hs = L.surface(h, w, (176, 172, 166), 705, mott=0.18)
    yy, xx = np.mgrid[0:h, 0:w]
    win = (yy > 30) & (yy < 70) & ((xx % 64) > 10) & ((xx % 64) < 50)
    hs[win] = (26, 26, 30)
    hs[(yy > 112)] *= np.array([1.1, 1.0, 0.5])                    # gelbe Kante unten (Warnstreifen am Plattformrand im Sprite)
    A.put(T, "house", hs)
    A.put(T, "houset", L.surface(128, 128, (150, 146, 140), 706, mott=0.18))
    hk = np.zeros((64, 64, 3)); yy, xx = np.mgrid[0:64, 0:64]
    hk[:] = (230, 190, 30); hk[((xx + yy) % 16) < 8] = (30, 26, 20)
    A.put(T, "hook", hk)
    A.put(T, "red", np.ones((32, 32, 3)) * np.array([255, 60, 40.0]))
    A.put(T, "white", np.ones((32, 32, 3)) * 240)
    A.put(T, "cable", np.ones((32, 32, 3)) * 40)
    x0_, y0_, w_, h_ = A.reg["soot"]; A.put(T, "soot", L.soot(h_, w_, 990 + y0_))
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ================================================================ Satellitenstation (g64 66; Truemmer 67/68)
# 2 x 2: vorn links ein achteckiger Kegelstumpf mit Rippen und zwei roten Lampen, darauf der dunkle Sockel mit der grossen Schuessel
# (weiss, schwarze Rippen, Gitter-Rueckseite; nach Sueden oben geneigt), ringsum duenne Antennen; hinten ein langer Maschinenblock mit
# Bogenfeldern und Aufbauten, vorn rechts eine Rohrleitung auf Stuetzen. Bauwerk A0MaydaySatStation = Werte der Satelliten-Uplink-Zentrale.
SAT_PAGE = "page-1436-mdsat.png"
SAT_NAME, SAT_ID = "mdsatstation.pie", "A0MaydaySatStation"
SAT_AT = L.Atlas(1024, 512, {
    "cone": (0, 0, 512, 192), "dish": (512, 0, 256, 256), "dishb": (768, 0, 128, 128), "dark": (896, 0, 64, 64), "red": (960, 0, 32, 32),
    "mach": (0, 192, 512, 128), "macht": (512, 256, 256, 128), "pipe": (768, 128, 128, 64), "ant": (960, 32, 32, 32), "conetop": (896, 64, 64, 64),
    "soot": (0, 320, 512, 192),
})
CONE = dict(x=-0.36, z=-0.42, r0=0.55, r1=0.19, h=0.72)


def sat_mesh():
    uv = SAT_AT.uv; M = L.Mesh(); cx, cz, r0, r1, hc = (CONE[k] for k in ("x", "z", "r0", "r1", "h"))
    n = 8
    for k in range(n):
        a0, a1 = 2 * math.pi * (k + 0.5) / n, 2 * math.pi * (k + 1.5) / n
        p0 = (cx + r0 * math.cos(a0), cz + r0 * math.sin(a0), 0.0); p1 = (cx + r0 * math.cos(a1), cz + r0 * math.sin(a1), 0.0)
        q1 = (cx + r1 * math.cos(a1), cz + r1 * math.sin(a1), hc); q0 = (cx + r1 * math.cos(a0), cz + r1 * math.sin(a0), hc)
        am = (a0 + a1) / 2
        M.quad(p0, p1, q1, q0, uv("cone", k / n, 1), uv("cone", (k + 1) / n, 1), uv("cone", (k + 1) / n, 0), uv("cone", k / n, 0),
               out=(math.cos(am), math.sin(am), 0.6))
    top = [(cx + r1 * math.cos(2 * math.pi * (k + 0.5) / n), cz + r1 * math.sin(2 * math.pi * (k + 0.5) / n)) for k in range(n)]
    for k in range(1, n - 1):
        M.tri((*top[0], hc), (*top[k], hc), (*top[k + 1], hc), uv("conetop", 0.5, 0.5), uv("conetop", 0.5, 0.5), uv("conetop", 0.5, 0.5), out=(0, 0, 1))
    # rote Lampen vorn am Kegel
    for am in (math.radians(235), math.radians(305)):
        rr = (r0 + r1) / 2 + 0.01; px, pz = cx + rr * math.cos(am), cz + rr * math.sin(am)
        box(M, uv, px - 0.03, px + 0.03, pz - 0.03, pz + 0.03, hc * 0.48, hc * 0.56, "red")
    # Sockel und Gabel
    box(M, uv, cx - 0.12, cx + 0.12, cz - 0.12, cz + 0.12, hc, hc + 0.30, "dark")
    cylinder(M, uv, cx, cz, 0.10, hc + 0.30, hc + 0.52, "dark", n=10)
    for sz in (-0.13, 0.13):
        box(M, uv, cx - 0.05, cx + 0.05, cz + sz - 0.03, cz + sz + 0.03, hc + 0.45, hc + 1.05, "dark")
    # Schuessel: Paraboloid, Achse nach Sueden (-z) und oben geneigt
    dc = np.array([cx - 0.12, cz, hc + 1.05]); R = 0.72; depth = 0.19
    axis = np.array([-0.25, -0.65, 0.72]); axis /= np.linalg.norm(axis)   # nach Suedsuedwest und oben: im Licht und von vorn einsehbar wie im Sprite
    e1 = np.array([1.0, 0.0, 0.0]); e1 = e1 - axis * float(e1 @ axis); e1 /= np.linalg.norm(e1)
    e2 = np.cross(axis, e1); e2 /= np.linalg.norm(e2)
    nr, na = 5, 16
    def P(rf, a, back=0.0):
        r = R * rf; d = depth * rf * rf
        return dc + e1 * r * math.cos(a) + e2 * r * math.sin(a) + axis * (d - depth * 0.5) - axis * back
    for i in range(nr):
        for j in range(na):
            a0, a1 = 2 * math.pi * j / na, 2 * math.pi * (j + 1) / na
            r0_, r1_ = i / nr, (i + 1) / nr
            c = [P(r0_, a0), P(r0_, a1), P(r1_, a1), P(r1_, a0)]
            t = [uv("dish", 0.5 + 0.5 * rr * math.cos(aa), 0.5 + 0.5 * rr * math.sin(aa)) for rr, aa in ((r0_, a0), (r0_, a1), (r1_, a1), (r1_, a0))]
            M.quad(*[tuple(q) for q in c], *t, out=tuple(axis))                  # Innenseite (zum Himmel)
            cb = [P(r0_, a0, 0.03), P(r0_, a1, 0.03), P(r1_, a1, 0.03), P(r1_, a0, 0.03)]
            M.quad(*[tuple(q) for q in cb], uv("dishb", 0, 0), uv("dishb", 1, 0), uv("dishb", 1, 1), uv("dishb", 0, 1), out=tuple(-axis))
    for j in range(na):                                           # Rand
        a0, a1 = 2 * math.pi * j / na, 2 * math.pi * (j + 1) / na
        c = [P(1, a0), P(1, a1), P(1, a1, 0.03), P(1, a0, 0.03)]
        mid = (P(1, a0) + P(1, a1)) / 2 - dc
        M.quad(*[tuple(q) for q in c], uv("dark", 0, 0), uv("dark", 1, 0), uv("dark", 1, 1), uv("dark", 0, 1), out=tuple(mid))
    beam(M, uv, dc + axis * 0.0, dc + axis * 0.42, 0.012, "dark")              # Erreger in der Mitte
    for j in range(3):
        a = 2 * math.pi * j / 3 + 0.4
        beam(M, uv, P(0.95, a), dc + axis * 0.42, 0.007, "dark")
    # Antennen rund um den Kegel
    for (ax_, az_) in ((-0.86, -0.22), (-0.52, -0.92), (-0.02, -0.70), (0.06, -0.08)):
        box(M, uv, ax_ - 0.04, ax_ + 0.04, az_ - 0.04, az_ + 0.04, 0.0, 0.10, "dark")
        beam(M, uv, (ax_, az_, 0.10), (ax_, az_, 0.50), 0.009, "ant")
    # Maschinenblock hinten (Bogenfelder auf der Suedseite), Aufbauten
    mx0, mx1, mz0, mz1, mh = -0.18, 0.68, 0.62, 0.98, 0.34
    c4 = [(mx0, mz0), (mx1, mz0), (mx1, mz1), (mx0, mz1)]
    for k in range(4):
        a, b = c4[k], c4[(k + 1) % 4]
        M.quad((*a, 0), (*b, 0), (*b, mh), (*a, mh), uv("mach", 0, 1), uv("mach", 1, 1), uv("mach", 1, 0), uv("mach", 0, 0),
               out=((a[0] + b[0]) / 2 - (mx0 + mx1) / 2, (a[1] + b[1]) / 2 - (mz0 + mz1) / 2, 0))
    M.quad(*[(*q, mh) for q in c4], uv("macht", 0, 0), uv("macht", 1, 0), uv("macht", 1, 1), uv("macht", 0, 1), out=(0, 0, 1))
    for (px_, pz_, r, h) in ((-0.06, 0.80, 0.07, 0.62), (0.10, 0.84, 0.05, 0.52), (0.40, 0.80, 0.06, 0.48), (0.56, 0.86, 0.045, 0.70)):
        cylinder(M, uv, px_, pz_, r, mh, h, "pipe", "dark", n=8)
    beam(M, uv, (0.30, 0.86, mh), (0.30, 0.86, mh + 0.38), 0.008, "ant")
    # Rohrleitung vorn rechts auf Stuetzen
    for z_ in (-0.52, -0.66):
        beam(M, uv, (0.15, z_, 0.12), (1.0, z_ - 0.12, 0.12), 0.035, "pipe")
    for x_ in (0.35, 0.62, 0.90):
        box(M, uv, x_ - 0.03, x_ + 0.03, -0.80, -0.44, 0.0, 0.10, "dark")
    box(M, uv, 0.55, 0.80, -0.82, -0.56, 0.0, 0.22, "dark")                    # Pumpenkasten an der Leitung (Sprite unten rechts)
    return M


def sat_texture():
    A = SAT_AT; T = np.zeros((A.h, A.w, 3), float); T[:] = (110, 106, 100)
    h, w = 192, 512
    c = L.surface(h, w, (206, 186, 140), 801, mott=0.2)               # beige Kegel mit Rippen
    yy, xx = np.mgrid[0:h, 0:w]
    rib = (xx % 64)
    c[(rib < 8)] *= 0.62; c[(rib >= 8) & (rib < 14)] *= 1.18
    door = (np.abs((xx % 512) - 448) < 20) & (yy > 100)
    c[door] = (40, 36, 34)
    c *= (1.0 - 0.3 * np.clip((yy / h - 0.85) / 0.15, 0, 1))[..., None]
    A.put(T, "cone", c)
    A.put(T, "conetop", L.surface(64, 64, (120, 112, 100), 802, mott=0.2))
    h = w = 256
    d = L.surface(h, w, (236, 236, 236), 803, mott=0.08)
    yy, xx = np.mgrid[0:h, 0:w]; rr = np.hypot(xx - 128, yy - 128) / 128; aa = np.arctan2(yy - 128, xx - 128)
    d[(np.abs(((aa / (2 * np.pi) * 24) % 1.0) - 0.5) > 0.42)] = (24, 24, 26)    # schwarze Rippen (radial)
    for rv in (0.3, 0.55, 0.8): d[np.abs(rr - rv) < 0.02] = (24, 24, 26)
    d *= (0.8 + 0.25 * (1 - rr))[..., None]
    A.put(T, "dish", d)
    db = np.zeros((128, 128, 3)); db[:] = (60, 60, 64); yy, xx = np.mgrid[0:128, 0:128]
    db[((xx % 16) < 3) | ((yy % 16) < 3)] = (140, 140, 146)
    A.put(T, "dishb", db)
    A.put(T, "dark", L.surface(64, 64, (64, 64, 68), 804, mott=0.2))
    A.put(T, "red", np.ones((32, 32, 3)) * np.array([255, 70, 50.0]))
    h, w = 128, 512
    m = L.surface(h, w, (96, 94, 92), 805, mott=0.2)
    yy, xx = np.mgrid[0:h, 0:w]
    cx_ = (xx % 64) - 32; arch = (np.hypot(cx_, (yy - 70) * 1.0) < 22) & (yy > 40) & (yy < 110)
    m[arch] *= 0.45; m[(np.abs(np.hypot(cx_, yy - 70) - 22) < 3) & (yy > 40) & (yy < 110)] *= 1.8
    A.put(T, "mach", m)
    A.put(T, "macht", L.surface(128, 256, (110, 108, 106), 806, mott=0.2))
    A.put(T, "pipe", L.surface(64, 128, (130, 130, 134), 807, mott=0.15))
    A.put(T, "ant", np.ones((32, 32, 3)) * 170)
    x0_, y0_, w_, h_ = A.reg["soot"]; A.put(T, "soot", L.soot(h_, w_, 990 + y0_))
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ================================================================ Buerokomplex (g64 69; Truemmer 70/71)
# 2 x 2: vier Fluegel um einen Innenhof mit gerundeten Aussenecken (Umriss als ein Block: 1.90 x 1.99, Eckradius 0.30, 0.92 hoch -
# Umriss-Vergleich 0.93), hinten hoeher, vorn niedriger, im Hof der hellere Treppenkern; vier Geschosse mit unterbrochenen schwarzen
# Fensterschlitzen, Dachrand, hinten rechts Dachaufbauten, hinten links zwei Antennen. Bauwerk A0MaydayOffice = Werte des Forschungszentrums (das
# Forschungsmodul arbeitet, das Gebaeude bleibt optisch gleich).
OF_PAGE = "page-1437-mdoffice.png"
OF_NAME, OF_EMPTY, OF_ID = "mdoffice.pie", "mdofficemod.pie", "A0MaydayOffice"
OF_AT = L.Atlas(1024, 512, {
    "wall": (0, 0, 1024, 256), "roof": (0, 256, 256, 256), "core": (256, 256, 256, 128), "unit": (512, 256, 128, 128),
    "gap": (640, 256, 64, 64), "ant": (704, 256, 32, 32), "rim": (512, 384, 256, 64), "soot": (768, 256, 256, 256),
})
OF = dict(hx=0.952, hz=0.994, r=0.30, h=0.92, gap=0.035)


def clip_rect(poly, x0, x1, z0, z1):
    """Vieleck auf ein Rechteck beschneiden (Sutherland-Hodgman)"""
    def clip(pts, ax, lim, keep_le):
        out = []
        for i in range(len(pts)):
            a, b = pts[i], pts[(i + 1) % len(pts)]
            ina = (a[ax] <= lim) if keep_le else (a[ax] >= lim); inb = (b[ax] <= lim) if keep_le else (b[ax] >= lim)
            if ina: out.append(a)
            if ina != inb:
                t = (lim - a[ax]) / (b[ax] - a[ax]); out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        return out
    for ax, lim, le in ((0, x0, False), (0, x1, True), (1, z0, False), (1, z1, True)):
        if not poly: break
        poly = clip(poly, ax, lim, le)
    return poly


def office_mesh():
    """vier Fluegel um einen Innenhof (Sprite: hinten hoch mit Dachaufbauten und Antennen, vorn niedriger), Treppenkern im Hof"""
    uv = OF_AT.uv; M = L.Mesh(); hx, hz, r, H = OF["hx"], OF["hz"], OF["r"], OF["h"]
    outer = []
    for cx_, cz_, a0 in ((hx - r, hz - r, 0), (-hx + r, hz - r, 90), (-hx + r, -hz + r, 180), (hx - r, -hz + r, 270)):
        for k in range(7):
            a = math.radians(a0 + 90 * k / 6); outer.append((cx_ + r * math.cos(a), cz_ + r * math.sin(a)))
    cx0, cx1, cz0, cz1 = -0.38, 0.46, -0.40, 0.36                  # Innenhof
    wings = [("N", (-1.1, 1.1, cz1, 1.1), H + 0.08), ("S", (-1.1, 1.1, -1.1, cz0), H - 0.05), ("W", (-1.1, cx0, cz0, cz1), H + 0.03),
             ("E", (cx1, 1.1, cz0, cz1), H)]
    tops = {}
    for nm, (x0, x1, z0, z1), hh in wings:
        poly = clip_rect(outer, x0, x1, z0, z1)
        area = sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))
        if area < 0: poly = poly[::-1]
        tops[nm] = hh
        per = 0.0
        for i in range(len(poly)):
            a, b = poly[i], poly[(i + 1) % len(poly)]
            ln = math.hypot(b[0] - a[0], b[1] - a[1])
            if ln < 1e-6: continue
            u0 = (per % 2.0) / 2.0
            M.quad((*a, 0.0), (*b, 0.0), (*b, hh), (*a, hh), uv("wall", u0, 1), uv("wall", u0 + ln / 2.0, 1), uv("wall", u0 + ln / 2.0, 1 - hh / 1.3),
                   uv("wall", u0, 1 - hh / 1.3), out=(b[1] - a[1], -(b[0] - a[0]), 0))
            per += ln
            on_outer = math.hypot(a[0], a[1]) > 0.75 and math.hypot(b[0], b[1]) > 0.75
            if on_outer:                                        # Dachrand aussen
                M.quad((*a, hh), (*b, hh), (*b, hh + 0.035), (*a, hh + 0.035), uv("rim", 0, 1), uv("rim", 1, 1), uv("rim", 1, 0), uv("rim", 0, 0),
                       out=(b[1] - a[1], -(b[0] - a[0]), 0))
        for i0_, i1_, i2_ in L.earclip(poly):
            M.tri(*[(*poly[j], hh) for j in (i0_, i1_, i2_)], *[uv("roof", (poly[j][0] + 1) / 2, (poly[j][1] + 1) / 2) for j in (i0_, i1_, i2_)], out=(0, 0, 1))
    # Hofboden und Treppenkern
    M.quad((cx0, cz0, 0.02), (cx1, cz0, 0.02), (cx1, cz1, 0.02), (cx0, cz1, 0.02), uv("gap", 0, 0), uv("gap", 1, 0), uv("gap", 1, 1), uv("gap", 0, 1), out=(0, 0, 1))
    box(M, uv, -0.14, 0.10, cz1 - 0.22, cz1 + 0.02, 0.0, H + 0.36, "core")
    # Dachaufbauten (Nordost, rosa-grau wie im Sprite) und Antennen (Nordwest)
    hN = tops["N"]
    for (x0, z0, w, d, hh) in ((0.20, 0.50, 0.18, 0.14, 0.10), (0.44, 0.45, 0.12, 0.20, 0.13), (0.28, 0.72, 0.22, 0.12, 0.08), (0.58, 0.70, 0.12, 0.12, 0.15),
                               (0.70, 0.48, 0.10, 0.10, 0.07), (0.05, 0.62, 0.10, 0.12, 0.06)):
        box(M, uv, x0, x0 + w, z0, z0 + d, hN - 0.02, hN - 0.02 + hh, "unit")
    for (ax_, az_, hh) in ((-0.42, 0.60, 0.55), (-0.25, 0.72, 0.42)):
        beam(M, uv, (ax_, az_, hN), (ax_, az_, hN + hh), 0.012, "ant")
    beam(M, uv, (0.75, 0.15, tops["E"]), (0.75, 0.15, tops["E"] + 0.30), 0.010, "ant")
    return M


def office_empty_mesh():
    uv = OF_AT.uv; M = L.Mesh()
    M.tri((0.0, 0.0, 0.5), (0.01, 0.0, 0.5), (0.0, 0.01, 0.5), uv("core", .5, .5), uv("core", .5, .5), uv("core", .5, .5), out=(0, 0, 1))
    return M


def office_texture():
    A = OF_AT; T = np.zeros((A.h, A.w, 3), float); T[:] = (110, 108, 104)
    h, w = 256, 1024
    wl = L.surface(h, w, (176, 172, 166), 901, mott=0.18, grain=0.14)
    yy, xx = np.mgrid[0:h, 0:w]
    hv = (1 - yy / h) * 1.0                                      # Hoehe in Kacheln (v = 1 - h)
    seg = (xx % 128) > 22                                        # lange Fensterschlitze mit breiten Stegen (wie im Sprite)
    for hb in (0.16, 0.40, 0.64, 0.88):                          # vier Geschosse (Wandhoehe bis 1.3 im Atlas)
        band = (hv * 1.3 > hb) & (hv * 1.3 < hb + 0.085) & seg
        wl[band] = (18, 18, 22)
        wl[(hv * 1.3 > hb + 0.085) & (hv * 1.3 < hb + 0.10)] *= 1.15   # helle Sturzkante
    wl[(xx % 256) < 5] *= 0.75                                    # Pfeiler-Fugen
    wl *= (1.0 - 0.25 * np.clip((yy / h - 0.9) / 0.1, 0, 1))[..., None]
    A.put(T, "wall", wl)
    rf = L.surface(256, 256, (140, 136, 130), 902, mott=0.2)
    A.put(T, "roof", rf)
    A.put(T, "core", L.surface(128, 256, (196, 194, 190), 903, mott=0.12))
    un = L.surface(128, 128, (206, 176, 164), 904, mott=0.25, grain=0.25)   # rosa-graue Dachaufbauten wie im Sprite
    A.put(T, "unit", un)
    A.put(T, "gap", L.surface(64, 64, (56, 56, 58), 905, mott=0.2))
    A.put(T, "ant", np.ones((32, 32, 3)) * 70)
    A.put(T, "rim", L.surface(64, 256, (160, 156, 150), 906, mott=0.15))
    x0_, y0_, w_, h_ = A.reg["soot"]; A.put(T, "soot", L.soot(h_, w_, 990 + y0_))
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ================================================================ Ablauf
def main():
    sd = os.path.join(OUT, "structs"); os.makedirs(sd, exist_ok=True)
    tp = os.path.join(OUT, "texpages"); os.makedirs(tp, exist_ok=True)
    msg = []
    bar = barracks_mesh(); bt = barracks_texture()
    msg.append("%s %d/%d" % ((BAR_NAME,) + L.write_pie(bar, os.path.join(sd, BAR_NAME), BAR_PAGE)))
    tow = lookout_mesh(); tt = lookout_texture()
    msg.append("%s %d/%d" % ((TOW_NAME,) + L.write_pie(tow, os.path.join(sd, TOW_NAME), TOW_PAGE)))
    crb, crj, crm = crane_base_mesh(), crane_jib_mesh(), crane_mount_mesh(); ct = crane_texture()
    wd = os.path.join(OUT, "components", "weapons"); os.makedirs(wd, exist_ok=True)
    msg.append("%s %d/%d" % ((CR_NAME,) + L.write_pie(crb, os.path.join(sd, CR_NAME), CR_PAGE)))
    with open(os.path.join(sd, CR_NAME), "a", encoding="latin-1", newline="\n") as f:
        f.write("CONNECTORS 1\n\t0 0 %d\n" % int(round(CR["top"] * 128)))          # Drehkranz auf der Plattform (x, z, Hoehe)
    msg.append("%s %d/%d" % ((CR_JIB,) + L.write_pie(crj, os.path.join(wd, CR_JIB), CR_PAGE)))
    msg.append("%s %d/%d" % ((CR_MOUNT,) + L.write_pie(crm, os.path.join(wd, CR_MOUNT), CR_PAGE)))
    sat = sat_mesh(); st = sat_texture()
    msg.append("%s %d/%d" % ((SAT_NAME,) + L.write_pie(sat, os.path.join(sd, SAT_NAME), SAT_PAGE)))
    off = office_mesh(); ot = office_texture()
    msg.append("%s %d/%d" % ((OF_NAME,) + L.write_pie(off, os.path.join(sd, OF_NAME), OF_PAGE)))
    L.write_pie(office_empty_mesh(), os.path.join(sd, OF_EMPTY), OF_PAGE)
    HALF = {BAR_PAGE, OF_PAGE, SAT_PAGE}                                   # (28.11.) Paket muss unter 400 MB bleiben: diese Seiten in halber Groesse
    for page, tex in ((BAR_PAGE, bt), (TOW_PAGE, tt), (CR_PAGE, ct), (SAT_PAGE, st), (OF_PAGE, ot)):
        (tex.resize((tex.width // 2, tex.height // 2), Image.LANCZOS) if page in HALF else tex).save(os.path.join(tp, page), optimize=True)
        old = os.path.join(tp, page[:-4] + ".ktx2")
        if os.path.exists(old): os.remove(old)
    # Ruinen nach den Truemmer-Bildern (g64 20, 5, 23, 68, 71): eingestuerzt (schraege Bruchkante, Reste beidseitig), Schutt
    def nz(seed, amp):
        rr = np.random.RandomState(seed); ph = rr.uniform(0, 6.3, 4)
        return lambda x, z: amp * (math.sin(5.1 * x + ph[0]) * 0.6 + math.sin(4.3 * z + ph[1]) * 0.6 + math.sin(11.0 * (x + z) + ph[2]) * 0.3)
    ruins = []
    def mkruin(M, uv, mats, page, name, h0, ax, az, hx, hz, nrub, seed, amp=0.20):
        R_ = L.double_sided(L.clip_below(M, h0, ax, az, nz(seed, amp)))
        L.mound(R_, uv, "soot", hx * 0.95, hz * 0.95, min(0.34, h0 * 0.6), seed + 2)   # verkohlter Schutthaufen fuellt das Innere
        L.rubble(R_, uv, mats + ["soot", "soot"], hx * 1.1, hz * 1.1, nrub, seed + 1)
        ruins.append((name, R_))
        L.write_pie(R_, os.path.join(sd, name), page)
        return R_
    ru_b = mkruin(bar, BAR_AT.uv, ["wall", "gable2", "roof", "dark"], BAR_PAGE, "mdbarracks_r.pie", 0.48, 0.0, 0.20, 0.95, 0.95, 26, 1101)
    ru_t = mkruin(tow, TOW_AT.uv, ["steel", "shaftd", "foot"], TOW_PAGE, "mdlookout_r.pie", 0.95, 0.30, -0.15, 0.45, 0.45, 14, 1201)
    ru_c = mkruin(crb, CR_AT.uv, ["steel", "steeld", "plat"], CR_PAGE, "mdcrane_r.pie", 0.55, 0.15, 0.0, 0.7, 0.8, 16, 1301)
    ru_s = mkruin(sat, SAT_AT.uv, ["dark", "cone", "dishb", "mach"], SAT_PAGE, "mdsatstation_r.pie", 0.92, 0.0, 0.10, 0.9, 0.9, 24, 1401)
    ru_o = mkruin(off, OF_AT.uv, ["wall", "roof", "gap", "core"], OF_PAGE, "mdoffice_r.pie", 0.62, 0.10, 0.15, 0.95, 0.95, 30, 1501)
    fj = os.path.join(OUT, "stats", "features.json")
    if os.path.exists(fj):
        F = json.load(open(fj, encoding="utf-8"))
        for rid, nm, w_, b_ in ((BAR_ID, "mdbarracks_r.pie", 2, 2), (TOW_ID, "mdlookout_r.pie", 1, 1), (CR_ID, "mdcrane_r.pie", 2, 2),
                                (SAT_ID, "mdsatstation_r.pie", 2, 2), (OF_ID, "mdoffice_r.pie", 2, 2)):
            L.ruin_feature(F, rid, nm, w_, b_)
        json.dump(F, open(fj, "w", encoding="utf-8"), indent=4, sort_keys=True)
    msg.append("Ruinen %d" % len(ruins))
    sj = os.path.join(OUT, "stats", "structure.json"); rj = os.path.join(OUT, "stats", "research.json")
    nres = nscr = 0
    if os.path.exists(sj):
        S = json.load(open(sj, encoding="utf-8")); R = json.load(open(rj, encoding="utf-8")) if os.path.exists(rj) else {}
        pairs = []
        kas = S.get("A0CryoFarm")
        if kas:
            q = dict(kas); q["id"] = BAR_ID; q["name"] = "Barracks Hall"; q["structureModel"] = [BAR_NAME]; q["width"] = 2; q["breadth"] = 2
            q.pop("baseModel", None); S[BAR_ID] = q; pairs.append(("A0CryoFarm", BAR_ID))
        snj = os.path.join(OUT, "stats", "sensor.json")
        crs = S.get("A0BaBaCrane")
        if crs and os.path.exists(snj):                        # Kran: wie der Scav-Kran (Bonus fuer A0BaBaCrane*), eigener Dreh-Turm, 2 x 2
            SN = json.load(open(snj, encoding="utf-8"))
            base_s = SN.get(crs.get("sensorID", "ScavCraneSensor"))
            if base_s:
                ns = dict(base_s); ns["id"] = CR_SENSOR; ns["name"] = "Gantry Crane Jib"; ns["sensorModel"] = CR_JIB; ns["mountModel"] = CR_MOUNT
                SN[CR_SENSOR] = ns; json.dump(SN, open(snj, "w", encoding="utf-8"), indent=4, sort_keys=True)
                q = dict(crs); q["id"] = CR_ID; q["name"] = "Gantry Crane"; q["structureModel"] = [CR_NAME]; q["sensorID"] = CR_SENSOR
                q["width"] = 2; q["breadth"] = 2; q.pop("baseModel", None); S[CR_ID] = q; pairs.append(("A0BaBaCrane", CR_ID))
        up = S.get("A0Sat-linkCentre")
        if up:                                                 # Satellitenstation = Uplink-Zentrale (gleiche Werte)
            q = dict(up); q["id"] = SAT_ID; q["name"] = "Satellite Station"; q["structureModel"] = [SAT_NAME]; q["width"] = 2; q["breadth"] = 2
            q.pop("baseModel", None)
            S[SAT_ID] = q; pairs.append(("A0Sat-linkCentre", SAT_ID))
        lab = S.get("A0ResearchFacility")
        if lab:                                                # Buerokomplex = Forschungszentrum (Modul wirkt, Aussehen bleibt)
            q = dict(lab); q["id"] = OF_ID; q["name"] = "Office Complex"; q["structureModel"] = [OF_NAME, OF_EMPTY, OF_NAME]
            q["width"] = 2; q["breadth"] = 2; q.pop("baseModel", None); S[OF_ID] = q; pairs.append(("A0ResearchFacility", OF_ID))
        src = S.get("A0BaBaLookout") or S.get("Sys-SensoTower02")
        if src:                                                # Aussichtsturm = Sensorturm
            q = dict(src); q["id"] = TOW_ID; q["name"] = "Lookout Tower"; q["structureModel"] = [TOW_NAME]; q["width"] = 1; q["breadth"] = 1
            q.pop("baseModel", None); S[TOW_ID] = q; pairs.append((src["id"], TOW_ID))
        json.dump(S, open(sj, "w", encoding="utf-8"), indent=4, sort_keys=True)
        for r in R.values():
            rs = r.get("resultStructures")
            for a, b in pairs:
                if isinstance(rs, list) and a in rs and b not in rs: rs.append(b); nres += 1
        if R: json.dump(R, open(rj, "w", encoding="utf-8"), indent=4, sort_keys=True)
        for root, _d, files in os.walk(os.path.join(OUT, "script")):
            for f in files:
                if not f.endswith(".js"): continue
                p = os.path.join(root, f); s = open(p, encoding="utf-8", errors="replace").read(); t = s
                for a, b in pairs:
                    if '"%s"' % b in t: continue
                    t = re.sub(r'enableStructure\("%s",\s*([^)]+)\);' % a, lambda m, b=b: '%s enableStructure("%s", %s);' % (m.group(0), b, m.group(1)), t)
                if '"A0MaydayOffice"' not in t:                              # (28.11.) ab Start wie im Grundspiel (dort in rules.js des Grundspiels)
                    t = re.sub(r'enableStructure\("A0MaydayBarracks",\s*([^)]+)\);', lambda m: '%s enableStructure("A0MaydayOffice", %s);' % (m.group(0), m.group(1)), t)
                if t != s: open(p, "w", encoding="utf-8").write(t); nscr += 1
    print("Mayday-Gebaeude: %s; Forschung %d, Skripte %d" % (", ".join(msg), nres, nscr))
    crane_view = L.Mesh(); crane_view.add(crb)
    crane_view.tris += crj.transformed(lambda v: L.rot_z((v[0], v[1], v[2] + CR['top']), math.pi / 4)).tris
    if PREVIEW:
        preview([(18, bar, bt, 64, 96), (3, tow, tt, 60.8, 104), (21, crane_view, ct, 64 - 0.15 * 32, 96), (66, sat, st, 64, 96), (69, off, ot, 64, 96),
                 (20, ru_b, bt, 64, 96), (5, ru_t, tt, 60.8, 104), (23, ru_c, ct, 64 - 0.15 * 32, 96), (68, ru_s, st, 64, 96), (71, ru_o, ot, 64, 96)])


def preview(items):
    from PIL import ImageDraw
    os.makedirs(PREVIEW, exist_ok=True)
    S = 5
    for i, M, tex, cx, cy in items:
        W = Image.new("RGB", (2 * (128 * S + 8), 128 * S + 24), (25, 25, 32)); d = ImageDraw.Draw(W)
        W.paste(L.sprite("g64", i, S), (0, 24)); W.paste(L.mayday(M.tris, tex, 0, S, size=128, cx=cx, cy=cy), (128 * S + 8, 24))
        d.text((6, 6), "Sprite g64 %d" % i, fill=(255, 230, 120)); d.text((128 * S + 14, 6), "Modell (gleiche Ansicht)", fill=(255, 230, 120))
        W.save(os.path.join(PREVIEW, "mdbuild_%d_vergleich.png" % i))
        W1 = Image.new("RGB", (2 * 136, 128), (25, 25, 32))
        W1.paste(L.sprite("g64", i, 1), (0, 0)); W1.paste(L.mayday(M.tris, tex, 0, 1, size=128, cx=cx, cy=cy), (136, 0))
        W1.resize((W1.width * 3, W1.height * 3), Image.NEAREST).save(os.path.join(PREVIEW, "mdbuild_%d_1zu1.png" % i))
        W2 = Image.new("RGB", (2 * 460, 460), (30, 30, 40))
        W2.paste(L.wz_view(M.tris, tex, 25, 40, size=460, scale=150, cyf=0.62), (0, 0)); W2.paste(L.wz_view(M.tris, tex, 205, 40, size=460, scale=150, cyf=0.62), (460, 0))
        W2.save(os.path.join(PREVIEW, "mdbuild_%d_wz.png" % i))
    print("Vorschau:", PREVIEW)


if __name__ == "__main__":
    main()
