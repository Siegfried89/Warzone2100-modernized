"""Schuetzengraeben und Gruben (Scav): zwei parallele, duenne Sandsack-Waende mit dunklem Dreckboden dazwischen.
Graeben (Typ WALL, je 4 Modelle: gerade, Kreuz, T, L):
  A0BaBaTrench             offen, an der Oberflaeche (Waende 26 hoch, Boden auf Bodenhoehe)
  A0BaBaTrenchCover        mit Abdeckung: weissgraues Tuch an zwei sehr duennen Holzstaeben auf den Sandsackwaenden
  A0BaBaTrenchDeep         offen, eingegraben (Boden 19,5 unter dem Gelaende, Brustwehr 13 hoch)
  A0BaBaTrenchDeepCover    eingegraben mit Abdeckung
Gruben (Typ DEFENSE, ohne Waffe = LEER, spaeter von Infanterie besetzbar):
  A0BaBaPitSquare / A0BaBaPitHex (quadratisch wie die Moerstellung / sechseckig wie die Scav-Raketenstellung), je auch ...Deep.
Textur: page-431-trench.png (trenchtex.py): Sandsack der Moerserstellung, Matsch, Tuch, Holz.
trench.py OUT"""
import sys, os, json, math
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trenchtex as TX
import sbuv as SB

OUT = sys.argv[1]
PAGE = "page-431-trench.png"
SIZE = float(TX.SZ)
LEN = 64.0                                         # halbe Kachellaenge (ein Feld = 128)
HI = 20.0                                          # halbe lichte Breite des Grabens (40 breit)
PX = 1.57                                          # Texel pro Einheit beim Sandsack (wie sandbag.py)
SBX, SBY = TX.SB_AT
U0, U1 = SBX + 0.5, SBX + 43.5                     # Sandsack-Muster im Atlas
V0, V1 = float(SBY), SBY + 112.0
# (Wunsch 18.11. 12:25) "Die Sandsackstellungen und -graeben wirken viel zu gross und zu massiv - nicht ganz so fett, viel duenner,
# an der Scav-Moerser-/Raketenstellung orientieren": Waende etwa halb so dick, niedriger (22 statt 26/28)
FLAT_OLD = [(0.0, 5.5, 6.0), (5.5, 11.0, 5.5), (11.0, 16.5, 4.8), (16.5, 22.0, 4.2)]
# (Wunsch 24.11. 15:33 "Die Graeben sind keine"): auch der gewoehnliche Graben ist eingegraben - Sohle 12 unter dem Gelaende (Engine:
# modoil senkt das Gelaende entlang der Rinne ab), Sandsack-Brustwehr bis 16,5 ueber dem Boden, aussen Aushub-Wall wie beim tiefen
FLAT = [(-12.0, -6.0, 6.0), (-6.0, 0.0, 6.0), (0.0, 5.5, 6.0), (5.5, 11.0, 5.5), (11.0, 16.5, 4.8)]
BERM_TOP = 11.0
# (17.11. 14:14) "Die Waelle muessen ueber dem Normalbodenniveau sein und der Graben tiefer": Sohle 24 unter dem Gelaende (= Absenkung
# in modoil), Brustwehr 13 ueber dem Gelaende; aussen ein Erdwall aus dem Aushub (berm), der das abgesenkte Gelaende rundum abdeckt
DEEP = [(-24.0, -18.0, 6.0), (-18.0, -12.0, 6.0), (-12.0, -6.0, 6.0), (-6.0, 0.0, 6.0), (0.0, 6.0, 6.0), (6.0, 11.0, 5.0)]
PIT_FLAT = [(0.0, 5.5, 7.0), (5.5, 11.0, 6.2), (11.0, 16.5, 5.4), (16.5, 22.0, 4.6)]
PIT_DEEP = [(-24.0, -16.0, 7.0), (-16.0, -8.0, 7.0), (-8.0, 0.0, 7.0), (0.0, 6.0, 7.0), (6.0, 11.0, 6.0)]
PIT_HI = 38.0                                      # lichte halbe Breite der Gruben (76)
SAG = 3.0                                          # Durchhang des Tuchs


class Model:
    def __init__(self):
        self.pts = []; self.pol = []
    def p(self, x, y, z):
        self.pts.append((x, y, z)); return len(self.pts) - 1
    def tri(self, a, b, c, ua, ub, uc, centre):
        A, B, C = (np.array(self.pts[i]) for i in (a, b, c))
        n = np.cross(B - A, C - A)
        if n @ ((A + B + C) / 3.0 - centre) < 0: b, c, ub, uc = c, b, uc, ub
        self.pol.append((a, b, c, ua, ub, uc))
    def quad_px(self, bl, br, tr, tl, uvs, centre):
        ids = [self.p(*v) for v in (bl, br, tr, tl)]
        uv = [(u / SIZE, v / SIZE) for (u, v) in uvs]
        self.tri(ids[0], ids[1], ids[2], uv[0], uv[1], uv[2], centre)
        self.tri(ids[0], ids[2], ids[3], uv[0], uv[2], uv[3], centre)
    def text(self):
        out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.pol))
        for a, b, c, ua, ub, uc in self.pol:
            out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
        out += ["CONNECTORS 1", "\t0 0 22", ""]
        return "\n".join(out)


rng_state = [4711]
def rnd(n):
    rng_state[0] = (rng_state[0] * 1103515245 + 12345) & 0x7fffffff
    return rng_state[0] % n

def rnd_uv(wpx, lpx):
    ua = U0 + rnd(int(max(1, (U1 - U0) - wpx)))
    va = V0 + rnd(int(max(1, (V1 - V0) - lpx)))
    return ua, va


# ---------------------------------------------------------------- Sandsack-Flaechen
def side_seg(m, p0, p1, y0, y1, centre):
    """senkrechte Seitenflaeche entlang der Strecke p0-p1 (x,z); Saecke liegen waagerecht. (17.11. 14:44) nahtlos: v nach der
    Weltkoordinate entlang der Wand, u nach der Hoehe (sbuv.py) - keine senkrechten Schnittkanten mehr"""
    for (a, b, uvs) in SB.side_pieces(p0, p1, y0, y1):
        m.quad_px((a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1]), (a[0], y1, a[1]), uvs, centre)


def top_quad(m, bl, br, tr, tl, y1, centre, along_len, across_w):
    """Oberseite (Viereck, bl->br entlang der Wand): Sackoberseiten liegen mit der langen Achse entlang der Wand (nahtlos, sbuv.py)"""
    for (q, uvs) in SB.top_pieces(bl, br, tr, tl, across_w):
        m.quad_px(*[(p[0], y1, p[1]) for p in q], uvs, centre)


# ---------------------------------------------------------------- Zellen-Raster
def classify(arms):
    """5 x 5 Raster, t[ix][iz]: 0 = -x/-z aussen, 1 = Wandband, 2 = Mitte, 3 = Wandband, 4 = +x/+z aussen. Typen: W Wand, F Boden, E leer"""
    t = [["E"] * 5 for _ in range(5)]
    for ix in (1, 2, 3):
        for iz in (1, 2, 3): t[ix][iz] = "W"
    t[2][2] = "F"
    if "+x" in arms: t[3][2] = "F"; t[4][2] = "F"; t[4][1] = "W"; t[4][3] = "W"
    if "-x" in arms: t[1][2] = "F"; t[0][2] = "F"; t[0][1] = "W"; t[0][3] = "W"
    if "+z" in arms: t[2][3] = "F"; t[2][4] = "F"; t[1][4] = "W"; t[3][4] = "W"
    if "-z" in arms: t[2][1] = "F"; t[2][0] = "F"; t[1][0] = "W"; t[3][0] = "W"
    return t


def bands(hi, w, edge):
    return [-edge, -(hi + w), -hi, hi, hi + w, edge]


def wall_courses(m, arms, hi, courses, edge=LEN):
    t = classify(arms)
    for (y0, y1, w) in courses:
        xb = bands(hi, w, edge); zb = xb
        for ix in range(5):
            for iz in range(5):
                if t[ix][iz] != "W": continue
                x0, x1, z0, z1 = xb[ix], xb[ix + 1], zb[iz], zb[iz + 1]
                c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
                if ix > 0 and t[ix - 1][iz] != "W": side_seg(m, (x0, z1), (x0, z0), y0, y1, c)
                if ix < 4 and t[ix + 1][iz] != "W": side_seg(m, (x1, z0), (x1, z1), y0, y1, c)
                if iz > 0 and t[ix][iz - 1] != "W": side_seg(m, (x0, z0), (x1, z0), y0, y1, c)
                if iz < 4 and t[ix][iz + 1] != "W": side_seg(m, (x1, z1), (x0, z1), y0, y1, c)
                # Oberseite: lange Achse entlang der laengeren Kantenlaenge
                if (x1 - x0) >= (z1 - z0):
                    n = max(1, int(round((x1 - x0) / max(z1 - z0, 1.0))))
                    for i in range(n):
                        a = x0 + (x1 - x0) * i / n; b = x0 + (x1 - x0) * (i + 1) / n
                        top_quad(m, (a, z1), (b, z1), (b, z0), (a, z0), y1, c, b - a, z1 - z0)
                else:
                    n = max(1, int(round((z1 - z0) / max(x1 - x0, 1.0))))
                    for i in range(n):
                        a = z0 + (z1 - z0) * i / n; b = z0 + (z1 - z0) * (i + 1) / n
                        top_quad(m, (x0, b), (x0, a), (x1, a), (x1, b), y1, c, b - a, x1 - x0)
    return t


def floor_cells(m, arms, hi, courses, fy, edge=LEN):
    """Dreckboden: komplett bedeckt, planar abgebildet (1 Texel pro Einheit, Muster ist kachelbar)"""
    t = classify(arms)
    xb = bands(hi, courses[-1][2], edge); zb = xb
    cen = np.array([0.0, fy - 100.0, 0.0])
    for ix in range(5):
        for iz in range(5):
            if t[ix][iz] != "F": continue
            x0, x1, z0, z1 = xb[ix], xb[ix + 1], zb[iz], zb[iz + 1]
            def uv(x, z): return (TX.MUD_AT[0] + (x + 64.0), TX.MUD_AT[1] + (z + 64.0))
            m.quad_px((x0, fy, z0), (x1, fy, z0), (x1, fy, z1), (x0, fy, z1), [uv(x0, z0), uv(x1, z0), uv(x1, z1), uv(x0, z1)], cen)


# ---------------------------------------------------------------- Abdeckung (Tuch + Staebe)
def box_wood(m, x0, x1, y0, y1, z0, z1, along):
    """duenner Holzstab; along = 'x' oder 'z'"""
    c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
    L = (x1 - x0) if along == "x" else (z1 - z0)
    ux = TX.WOOD_AT[0] + 8.0; uy = TX.WOOD_AT[1] + 4.0
    lp = min(L, 120.0)
    # Stab-Flaechen: v entlang des Stabs
    def q(a, b, cc, d):
        m.quad_px(a, b, cc, d, [(ux, uy), (ux, uy + lp), (ux + 2.0, uy + lp), (ux + 2.0, uy)] if along == "x" else
                  [(ux, uy), (ux, uy + lp), (ux + 2.0, uy + lp), (ux + 2.0, uy)], c)
    if along == "x":
        q((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)); q((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0))
        q((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)); q((x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0))
    else:
        q((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)); q((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1))
        q((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)); q((x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0))
    # Stirnflaechen
    cap = [(ux, uy), (ux, uy + 2.0), (ux + 2.0, uy + 2.0), (ux + 2.0, uy)]
    if along == "x":
        m.quad_px((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), cap, c); m.quad_px((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), cap, c)
    else:
        m.quad_px((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), cap, c); m.quad_px((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), cap, c)


def cover(m, arms, ytop, wt):
    c = HI + wt / 2.0                         # Mittellinie der Wandoberseite
    yst = ytop + 2.0                          # Oberkante der Staebe = Tuchkante
    h = 1.0                                   # halbe Stabdicke
    S = []                                    # Staebe: (achse, fest, a0, a1)
    for d in ("+x", "-x", "+z", "-z"):
        if d in arms:
            sg = 1.0 if d[0] == "+" else -1.0
            if d[1] == "x":
                S += [("x", c, sg * c, sg * LEN), ("x", -c, sg * c, sg * LEN)]
            else:
                S += [("z", c, sg * c, sg * LEN), ("z", -c, sg * c, sg * LEN)]
        else:
            sg = 1.0 if d[0] == "+" else -1.0
            S.append(("z", sg * c, -c, c) if d[1] == "x" else ("x", sg * c, -c, c))
    for (ax, fixed, a0, a1) in S:
        lo, hi_ = min(a0, a1) - h, max(a0, a1) + h
        if ax == "x": box_wood(m, lo, hi_, ytop, yst, fixed - h, fixed + h, "x")
        else: box_wood(m, fixed - h, fixed + h, ytop, yst, lo, hi_, "z")

    def g(x, z):
        ax = (1.0 - (z / c) ** 2) if ("+x" in arms or "-x" in arms) else 0.0
        az = (1.0 - (x / c) ** 2) if ("+z" in arms or "-z" in arms) else 0.0
        v = max(ax, az, 0.0)
        for d in ("+x", "-x", "+z", "-z"):
            if d in arms: continue
            opp = ("-" if d[0] == "+" else "+") + d[1]
            if opp not in arms: continue                       # nur geschlossene Enden einer vorhandenen Achse
            coord = x if d[1] == "x" else z
            out = max(0.0, coord if d[0] == "+" else -coord)
            v *= max(0.0, 1.0 - (out / c) ** 2)
        return v

    rects = [(-c, c, -c, c)]
    if "+x" in arms: rects.append((c, LEN, -c, c))
    if "-x" in arms: rects.append((-LEN, -c, -c, c))
    if "+z" in arms: rects.append((-c, c, c, LEN))
    if "-z" in arms: rects.append((-c, c, -LEN, -c))
    cen = np.array([0.0, yst - 100.0, 0.0])
    for (x0, x1, z0, z1) in rects:
        nx = max(1, int(round((x1 - x0) / 6.0))); nz = max(1, int(round((z1 - z0) / 6.0)))
        for i in range(nx):
            for j in range(nz):
                xa = x0 + (x1 - x0) * i / nx; xb_ = x0 + (x1 - x0) * (i + 1) / nx
                za = z0 + (z1 - z0) * j / nz; zb_ = z0 + (z1 - z0) * (j + 1) / nz
                def P(x, z): return (x, yst - SAG * g(x, z), z)
                def uv(x, z): return (TX.CLOTH_AT[0] + (x + 64.0), TX.CLOTH_AT[1] + (z + 64.0))
                m.quad_px(P(xa, za), P(xb_, za), P(xb_, zb_), P(xa, zb_), [uv(xa, za), uv(xb_, za), uv(xb_, zb_), uv(xa, zb_)], cen)


# ---------------------------------------------------------------- (17.11. 14:14) Erdwall um tiefe Stellungen
BERM_R = 40.0          # (24.11.) Abstand von der Wand, bei dem der Wall den Boden erreicht - das Gelaende sinkt nur noch im eigenen Feld (Rinne)
BERM_EXT = 80.0        # (24.11.) so weit (vom Feldmittelpunkt) reicht der Wall ueber geschlossene Seiten hinaus (knapp ueber die Feldkante)
BERM_STEP = 20.0


def berm(m, t, xb, mask, top):
    """Aushub als Erdwall auf allen freien Zellen (E) des Felds und ueber die geschlossenen Seiten hinaus bis zur Mitte der Nachbarfelder
    (dort senkt das Gelaendenetz unter der Stellung mit ab). Hoehe: an der Wand = Brustwehr, nach aussen flach auslaufend."""
    n = len(t)
    walls = [(xb[i], xb[i + 1], xb[j], xb[j + 1]) for i in range(n) for j in range(n)
             if t[i][j] == "W" and xb[i + 1] - xb[i] > 0.01 and xb[j + 1] - xb[j] > 0.01]
    closed = {"+x": not (mask & 2), "-x": not (mask & 8), "+z": not (mask & 1), "-z": not (mask & 4)}

    def band(c):
        for i in range(n):
            if xb[i] <= c <= xb[i + 1]: return i
        return None

    def kind(cx, cz):
        """'B' Wall, 'I' Stellung (Wand/Boden), None nichts"""
        if abs(cx) < LEN and abs(cz) < LEN:
            i, j = band(cx), band(cz)
            return "B" if t[i][j] == "E" else "I"
        if abs(cx) > BERM_EXT or abs(cz) > BERM_EXT: return None
        ox = "+x" if cx > LEN else ("-x" if cx < -LEN else None)
        oz = "+z" if cz > LEN else ("-z" if cz < -LEN else None)
        if ox and oz: return "B" if (closed[ox] and closed[oz]) else None
        return "B" if closed[ox or oz] else None

    def H(x, z):
        d = min(math.hypot(max(r[0] - x, 0.0, x - r[1]), max(r[2] - z, 0.0, z - r[3])) for r in walls) if walls else 99.0
        h = top * max(0.0, 1.0 - d / BERM_R)
        e = 1e9
        if closed["+x"]: e = min(e, BERM_EXT - x)
        if closed["-x"]: e = min(e, BERM_EXT + x)
        if closed["+z"]: e = min(e, BERM_EXT - z)
        if closed["-z"]: e = min(e, BERM_EXT + z)
        h = min(h, top * max(0.0, e) / 48.0)
        return h - 1.0 + min(1.0, h)          # am Rand 1 unter den Boden (kein Flimmern), sonst knapp darueber

    base = set(round(v, 3) for v in xb) | {-BERM_EXT, -112.0, -96.0, -80.0, 80.0, 96.0, 112.0, BERM_EXT}
    cs = sorted(base)
    xs = []
    for a, b in zip(cs[:-1], cs[1:]):
        k = max(1, int(math.ceil((b - a) / BERM_STEP - 1e-6)))
        xs += [a + (b - a) * q / k for q in range(k)]
    xs.append(cs[-1])
    N = len(xs) - 1
    K = [[kind((xs[i] + xs[i + 1]) / 2, (xs[j] + xs[j + 1]) / 2) for j in range(N)] for i in range(N)]
    Hs = [[H(xs[i], xs[j]) for j in range(N + 1)] for i in range(N + 1)]

    def wrap(c):
        return -128.0 if c > LEN else (128.0 if c < -LEN else 0.0)

    for i in range(N):
        for j in range(N):
            if K[i][j] != "B": continue
            x0, x1, z0, z1 = xs[i], xs[i + 1], xs[j], xs[j + 1]
            sx, sz = wrap((x0 + x1) / 2), wrap((z0 + z1) / 2)
            def uv(x, z): return (TX.EARTH_AT[0] + (x + sx + 64.0), TX.EARTH_AT[1] + (z + sz + 64.0))
            h00, h10, h11, h01 = Hs[i][j], Hs[i + 1][j], Hs[i + 1][j + 1], Hs[i][j + 1]
            cen = np.array([(x0 + x1) / 2, min(h00, h10, h11, h01) - 100.0, (z0 + z1) / 2])
            m.quad_px((x0, h00, z0), (x1, h10, z0), (x1, h11, z1), (x0, h01, z1), [uv(x0, z0), uv(x1, z0), uv(x1, z1), uv(x0, z1)], cen)
            # Seitenschuerze, wo der Wall aufhoert (offene Seite zum Nachbarn, Ende der Verlaengerung)
            for (ii, jj, pa, pb, ha, hb) in ((i - 1, j, (x0, z1), (x0, z0), h01, h00), (i + 1, j, (x1, z0), (x1, z1), h10, h11),
                                             (i, j - 1, (x0, z0), (x1, z0), h00, h10), (i, j + 1, (x1, z1), (x0, z1), h11, h01)):
                nb = K[ii][jj] if (0 <= ii < N and 0 <= jj < N) else None
                if nb is not None or max(ha, hb) < 0.3: continue
                c = np.array([(x0 + x1) / 2, 0.0, (z0 + z1) / 2])
                ids = [m.p(pa[0], ha - 40.0, pa[1]), m.p(pb[0], hb - 40.0, pb[1]), m.p(pb[0], hb, pb[1]), m.p(pa[0], ha, pa[1])]
                u0 = TX.EARTH_AT[0] + 4.0; v0 = TX.EARTH_AT[1] + 4.0; L = math.hypot(pb[0] - pa[0], pb[1] - pa[1])
                uvs = [(u0 / SIZE, (v0 + 40) / SIZE), ((u0 + L) / SIZE, (v0 + 40) / SIZE), ((u0 + L) / SIZE, v0 / SIZE), (u0 / SIZE, v0 / SIZE)]
                m.tri(ids[0], ids[1], ids[2], uvs[0], uvs[1], uvs[2], c)
                m.tri(ids[0], ids[2], ids[3], uvs[0], uvs[2], uvs[3], c)


# ---------------------------------------------------------------- Graeben
def trench(arms, deep, covered, mask=None):
    rng_state[0] = 4711 + len(arms) * 17 + (7 if deep else 0)
    m = Model()
    courses = DEEP if deep else FLAT
    wall_courses(m, arms, HI, courses)
    fy = courses[0][0] + 0.3                       # (24.11.) beide eingegraben
    floor_cells(m, arms, HI, courses, fy)
    if covered: cover(m, arms, courses[-1][1], courses[-1][2])
    if mask is not None: berm(m, classify(arms), bands(HI, courses[-1][2], LEN), mask, min(courses[-1][1], BERM_TOP))
    return m


# ---------------------------------------------------------------- Gruben
def pit_square(deep):
    rng_state[0] = 9001 + (3 if deep else 0)
    m = Model()
    courses = PIT_DEEP if deep else PIT_FLAT
    wall_courses(m, (), PIT_HI, courses)
    floor_cells(m, (), PIT_HI, courses, (courses[0][0] + 0.3) if deep else 0.6)
    return m


def pit_hex(deep):
    """regelmaessiges Sechseck, flache Seiten nach +z/-z, Ecken nach +-x"""
    rng_state[0] = 9101 + (3 if deep else 0)
    m = Model()
    courses = PIT_DEEP if deep else PIT_FLAT
    ai = PIT_HI - 2.0                                    # lichter Radius bis zur Seite (Apothem)
    def poly(a):                                         # Sechseck mit Apothem a; Ecken bei 0,60,...Grad
        r = a / math.cos(math.radians(30))
        return [(r * math.cos(math.radians(60 * k)), r * math.sin(math.radians(60 * k))) for k in range(6)]
    P_in = poly(ai)
    for (y0, y1, w) in courses:
        P_out = poly(ai + w)
        for k in range(6):
            k2 = (k + 1) % 6
            a_i, b_i, a_o, b_o = P_in[k], P_in[k2], P_out[k], P_out[k2]
            c = np.array([(a_i[0] + b_i[0] + a_o[0] + b_o[0]) / 4, (y0 + y1) / 2, (a_i[1] + b_i[1] + a_o[1] + b_o[1]) / 4])
            side_seg(m, (b_i[0], b_i[1]), (a_i[0], a_i[1]), y0, y1, c)            # Innenflaeche (zur Grube)
            side_seg(m, (a_o[0], a_o[1]), (b_o[0], b_o[1]), y0, y1, c)            # Aussenflaeche
            L = math.hypot(b_i[0] - a_i[0], b_i[1] - a_i[1])
            top_quad(m, a_i, b_i, b_o, a_o, y1, c, L, w)
    fy = (courses[0][0] + 0.3) if deep else 0.6
    cen = np.array([0.0, fy - 100.0, 0.0])
    def uv(x, z): return (TX.MUD_AT[0] + (x + 64.0), TX.MUD_AT[1] + (z + 64.0))
    for k in range(6):
        a, b = P_in[k], P_in[(k + 1) % 6]
        ids = [m.p(0.0, fy, 0.0), m.p(a[0], fy, a[1]), m.p(b[0], fy, b[1])]
        m.tri(ids[0], ids[1], ids[2], tuple(v / SIZE for v in uv(0, 0)), tuple(v / SIZE for v in uv(*a)), tuple(v / SIZE for v in uv(*b)), cen)
    return m


# ---------------------------------------------------------------- (17.11.) Stellungen mit beliebigen offenen Seiten
# Wunsch 17.11. 13:13: "Die Stellungen haben noch offene Stellen und sind nicht richtig verbunden. Ausserdem braucht es eine Oeffnung
# zum Inneren." Die Engine (modfort.cpp) bestimmt je Feld die offenen Seiten (angrenzende Graeben/Gruben + eine Oeffnung zur eigenen
# Basis hin) und zeichnet dafuer das passende Modell <kuerzel>_m<maske>.pie (Maske: 1 = Norden (-y Karte = +z Modell), 2 = Osten (+x),
# 4 = Sueden (-z), 8 = Westen (-x)). Gruben bekommen dabei Gaenge in Grabenbreite zu den offenen Seiten - so schliessen Graben und
# Grube lueckenlos aneinander.
def mask_arms(mask):
    arms = []
    if mask & 1: arms.append("+z")
    if mask & 2: arms.append("+x")
    if mask & 4: arms.append("-z")
    if mask & 8: arms.append("-x")
    return tuple(arms)


def pit_classify(arms):
    """9 x 9 Raster fuer Gruben mit Gaengen: Baender [-64, -(P+w), -P, -(H+w), -H, H, H+w, P, P+w, 64]
    0 aussen | 1 Grubenwand | 2,3 Grubeninneres (seitlich) | 4 Mitte | 5,6 Inneres | 7 Grubenwand | 8 aussen"""
    t = [["E"] * 9 for _ in range(9)]
    for i in range(1, 8):
        for j in range(1, 8):
            t[i][j] = "F" if (2 <= i <= 6 and 2 <= j <= 6) else "W"
    if "+x" in arms:
        t[7][4] = "F"; t[8][4] = "F"; t[8][3] = "W"; t[8][5] = "W"
    if "-x" in arms:
        t[1][4] = "F"; t[0][4] = "F"; t[0][3] = "W"; t[0][5] = "W"
    if "+z" in arms:
        t[4][7] = "F"; t[4][8] = "F"; t[3][8] = "W"; t[5][8] = "W"
    if "-z" in arms:
        t[4][1] = "F"; t[4][0] = "F"; t[3][0] = "W"; t[5][0] = "W"
    return t


def pit_bands(P, H, w, edge=LEN):
    return [-edge, -(P + w), -P, -(H + w), -H, H, H + w, P, P + w, edge]


def grid_walls(m, t, bands_fn, courses):
    n = len(t)
    for (y0, y1, w) in courses:
        xb = bands_fn(w); zb = xb
        for ix in range(n):
            for iz in range(n):
                if t[ix][iz] != "W": continue
                x0, x1, z0, z1 = xb[ix], xb[ix + 1], zb[iz], zb[iz + 1]
                if x1 - x0 < 0.01 or z1 - z0 < 0.01: continue
                c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
                if ix > 0 and t[ix - 1][iz] != "W": side_seg(m, (x0, z1), (x0, z0), y0, y1, c)
                if ix == 0: side_seg(m, (x0, z1), (x0, z0), y0, y1, c)
                if ix < n - 1 and t[ix + 1][iz] != "W": side_seg(m, (x1, z0), (x1, z1), y0, y1, c)
                if ix == n - 1: side_seg(m, (x1, z0), (x1, z1), y0, y1, c)
                if iz > 0 and t[ix][iz - 1] != "W": side_seg(m, (x0, z0), (x1, z0), y0, y1, c)
                if iz == 0: side_seg(m, (x0, z0), (x1, z0), y0, y1, c)
                if iz < n - 1 and t[ix][iz + 1] != "W": side_seg(m, (x1, z1), (x0, z1), y0, y1, c)
                if iz == n - 1: side_seg(m, (x1, z1), (x0, z1), y0, y1, c)
                if (x1 - x0) >= (z1 - z0):
                    k = max(1, int(round((x1 - x0) / max(z1 - z0, 1.0))))
                    for i in range(k):
                        a = x0 + (x1 - x0) * i / k; b = x0 + (x1 - x0) * (i + 1) / k
                        top_quad(m, (a, z1), (b, z1), (b, z0), (a, z0), y1, c, b - a, z1 - z0)
                else:
                    k = max(1, int(round((z1 - z0) / max(x1 - x0, 1.0))))
                    for i in range(k):
                        a = z0 + (z1 - z0) * i / k; b = z0 + (z1 - z0) * (i + 1) / k
                        top_quad(m, (x0, b), (x0, a), (x1, a), (x1, b), y1, c, b - a, x1 - x0)


def grid_floor(m, t, bands, fy):
    n = len(t)
    cen = np.array([0.0, fy - 100.0, 0.0])
    def uv(x, z): return (TX.MUD_AT[0] + (x + 64.0), TX.MUD_AT[1] + (z + 64.0))
    for ix in range(n):
        for iz in range(n):
            if t[ix][iz] != "F": continue
            x0, x1, z0, z1 = bands[ix], bands[ix + 1], bands[iz], bands[iz + 1]
            if x1 - x0 < 0.01 or z1 - z0 < 0.01: continue
            m.quad_px((x0, fy, z0), (x1, fy, z0), (x1, fy, z1), (x0, fy, z1), [uv(x0, z0), uv(x1, z0), uv(x1, z1), uv(x0, z1)], cen)


def pit_mask(mask, deep, seed):
    rng_state[0] = seed + mask * 31
    m = Model()
    courses = PIT_DEEP if deep else PIT_FLAT
    arms = mask_arms(mask)
    t = pit_classify(arms)
    grid_walls(m, t, lambda w: pit_bands(PIT_HI, HI, w), courses)
    grid_floor(m, t, pit_bands(PIT_HI, HI, courses[-1][2]), (courses[0][0] + 0.3) if deep else 0.6)
    if deep: berm(m, t, pit_bands(PIT_HI, HI, courses[-1][2]), mask, courses[-1][1])
    return m


def pit_hex_mask(mask, deep, seed):
    """(Wunsch 18.11. 12:49 "Vorschau und Ergebnis passen nicht - rund wird zu eckig, eckig, hex ... alles durcheinander")
    Sechseck-Grube mit Gaengen zu den offenen Seiten - bisher bekam die Sechseck-Grube die eckigen Varianten der Vierecks-Grube.
    Sechseck wie pit_hex (flache Seiten nach +-z, Ecken nach +-x); Gaenge in Grabenbreite wie bei der runden Grube."""
    rng_state[0] = seed + mask * 31
    m = Model()
    courses = PIT_DEEP if deep else PIT_FLAT
    ai = PIT_HI - 2.0
    DIRS = {1: (0.0, 1.0), 2: (1.0, 0.0), 4: (0.0, -1.0), 8: (-1.0, 0.0)}
    opens = [DIRS[b] for b in (1, 2, 4, 8) if mask & b]
    def poly(a):
        r = a / math.cos(math.radians(30))
        return [(r * math.cos(math.radians(60 * k)), r * math.sin(math.radians(60 * k))) for k in range(6)]
    def inside(pt, P):
        for k in range(6):
            a, b = P[k], P[(k + 1) % 6]
            if (b[0] - a[0]) * (pt[1] - a[1]) - (b[1] - a[1]) * (pt[0] - a[0]) < -1e-6: return False
        return True
    def cut(pt, w):
        """Wandstueck liegt in einem Gang (Gangbreite + halbe Wanddicke)"""
        for e in opens:
            along = pt[0] * e[0] + pt[1] * e[1]; lat = -pt[0] * e[1] + pt[1] * e[0]
            if along > 0 and abs(lat) < HI + w * 0.5: return True
        return False
    P_in = poly(ai)
    SUB = 6
    for (y0, y1, w) in courses:
        P_out = poly(ai + w)
        for k in range(6):
            k2 = (k + 1) % 6
            for j in range(SUB):
                t0, t1 = j / SUB, (j + 1) / SUB
                L = lambda A, B, t: (A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * t)
                a_i, b_i = L(P_in[k], P_in[k2], t0), L(P_in[k], P_in[k2], t1)
                a_o, b_o = L(P_out[k], P_out[k2], t0), L(P_out[k], P_out[k2], t1)
                mid = ((a_i[0] + b_i[0]) / 2, (a_i[1] + b_i[1]) / 2)
                if cut(mid, w): continue
                c = np.array([(a_i[0] + b_i[0] + a_o[0] + b_o[0]) / 4, (y0 + y1) / 2, (a_i[1] + b_i[1] + a_o[1] + b_o[1]) / 4])
                side_seg(m, b_i, a_i, y0, y1, c)
                side_seg(m, a_o, b_o, y0, y1, c)
                top_quad(m, a_i, b_i, b_o, a_o, y1, c, math.hypot(b_i[0] - a_i[0], b_i[1] - a_i[1]), w)
                # Stirnseiten an den Gang-Oeffnungen
                for (ii, oo, nb_t) in ((a_i, a_o, t0 - 0.5 / SUB), (b_i, b_o, t1 + 0.5 / SUB)):
                    kk, tt = (k, nb_t) if 0.0 <= nb_t <= 1.0 else (((k - 1) % 6, nb_t + 1.0) if nb_t < 0 else ((k + 1) % 6, nb_t - 1.0))
                    nb = L(P_in[kk], P_in[(kk + 1) % 6], tt)
                    if cut(nb, w): side_seg(m, ii, oo, y0, y1, c)
        # Gaenge: zwei Sandsackwaende in Grabenbreite vom Sechseck bis zur Feldkante
        for e in opens:
            n = (-e[1], e[0])
            def P(al, lat): return (e[0] * al + n[0] * lat, e[1] * al + n[1] * lat)
            for side in (1.0, -1.0):
                l0, l1 = HI * side, (HI + w) * side
                # Beginn: wo die Gangwand die Innenkante des Sechsecks verlaesst
                a_start = 0.0
                while inside(P(a_start, (l0 + l1) / 2), P_in) and a_start < LEN: a_start += 0.5
                a_start = max(0.0, a_start - 1.0)
                bl, br, tr, tl = P(a_start, l0), P(LEN, l0), P(LEN, l1), P(a_start, l1)
                c = np.array([(bl[0] + tr[0]) / 2, (y0 + y1) / 2, (bl[1] + tr[1]) / 2])
                side_seg(m, bl, br, y0, y1 + 0.15, c)
                side_seg(m, tr, tl, y0, y1 + 0.15, c)
                top_quad(m, bl, br, tr, tl, y1 + 0.15, c, LEN - a_start, w)
    fy = (courses[0][0] + 0.3) if deep else 0.6
    cen = np.array([0.0, fy - 100.0, 0.0])
    def uv(x, z): return (TX.MUD_AT[0] + (x + 64.0), TX.MUD_AT[1] + (z + 64.0))
    P_f = poly(ai + 1.0)
    for k in range(6):
        a, b = P_f[k], P_f[(k + 1) % 6]
        ids = [m.p(0.0, fy, 0.0), m.p(a[0], fy, a[1]), m.p(b[0], fy, b[1])]
        m.tri(ids[0], ids[1], ids[2], tuple(v / SIZE for v in uv(0, 0)), tuple(v / SIZE for v in uv(*a)), tuple(v / SIZE for v in uv(*b)), cen)
    for e in opens:
        n = (-e[1], e[0])
        def P(al, lat): return (e[0] * al + n[0] * lat, e[1] * al + n[1] * lat)
        q = [P(ai * 0.8, -HI), P(LEN, -HI), P(LEN, HI), P(ai * 0.8, HI)]
        m.quad_px(*[(x, fy + 0.05, z) for (x, z) in q], [uv(x, z) for (x, z) in q], cen)
    if deep:
        t = pit_classify(mask_arms(mask))
        berm(m, t, pit_bands(PIT_HI, HI, courses[-1][2]), mask, courses[-1][1])
    return m


SHAPES = {"h": ("-x", "+x"), "x": ("-x", "+x", "+z", "-z"), "t": ("-x", "+x", "+z"), "l": ("-x", "+z")}
VARIANTS = {   # Kuerzel: (tief, Abdeckung)
    "trnf": (False, False), "trnc": (False, True), "trdf": (True, False), "trdc": (True, True),
}

if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    TX.build().save(os.path.join(OUT, "texpages", PAGE))
    names = {}
    for key, (deep, cov) in VARIANTS.items():
        for s, arms in SHAPES.items():
            m = trench(arms, deep, cov)
            fn = "%s_%s.pie" % (key, s)
            open(os.path.join(OUT, "structs", fn), "w", encoding="latin-1", newline="").write(m.text())
        names[key] = ["%s_h.pie" % key, "%s_x.pie" % key, "%s_t.pie" % key, "%s_l.pie" % key]
    # (Wunsch 18.11. 12:49 "Vorschau und Ergebnis passen nicht"): das Grundmodell (Bauplan beim Platzieren, Baumenue) ist dieselbe Grube wie
    # die fertige einzelne Stellung - Oeffnung nach Sueden (Modell -z), das Ziehen dreht sie in die gezogene Richtung (Engine: modfort)
    pits = {"pitsq": pit_mask(4, False, 9001), "pitsq_d": pit_mask(4, True, 9004), "pithx": pit_hex_mask(4, False, 9101), "pithx_d": pit_hex_mask(4, True, 9104)}
    for k, m in pits.items():
        open(os.path.join(OUT, "structs", k + ".pie"), "w", encoding="latin-1", newline="").write(m.text())
    # (17.11.) Varianten je offener Seitenkombination (16 je Art) fuer die Engine (modfort.cpp)
    nvar = 0
    for key, (deep, cov) in VARIANTS.items():
        for mask in range(16):
            m = trench(mask_arms(mask), deep, cov, mask)
            open(os.path.join(OUT, "structs", "%s_m%d.pie" % (key, mask)), "w", encoding="latin-1", newline="").write(m.text()); nvar += 1
    for key, deep, seed in (("pitsq", False, 9001), ("pitsq_d", True, 9004), ("pithx", False, 9101), ("pithx_d", True, 9104)):
        for mask in range(16):
            m = pit_hex_mask(mask, deep, seed) if key.startswith("pithx") else pit_mask(mask, deep, seed)
            open(os.path.join(OUT, "structs", "%s_m%d.pie" % (key, mask)), "w", encoding="latin-1", newline="").write(m.text()); nvar += 1
    os.makedirs(os.path.join(OUT, "mf"), exist_ok=True)
    fort = [("A0BaBaTrench", "trnf"), ("A0BaBaTrenchCover", "trnc"), ("A0BaBaTrenchDeep", "trdf"), ("A0BaBaTrenchDeepCover", "trdc"),
            ("A0BaBaPitSquare", "pitsq"), ("A0BaBaPitSquareDeep", "pitsq_d"), ("A0BaBaPitHex", "pithx"), ("A0BaBaPitHexDeep", "pithx_d")]
    open(os.path.join(OUT, "mf", "fort.txt"), "w", newline="\n").write("".join("%s %s\n" % f for f in fort))
    print("Stellungen: %d Varianten (offene Seiten), mf/fort.txt" % nvar)

    # ---- Stats
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    wall = st["A0BaBaSandbagWall"]
    new = [("A0BaBaTrench", "Trench", "trnf", 160, 12, 12), ("A0BaBaTrenchCover", "Covered Trench", "trnc", 140, 16, 14),
           ("A0BaBaTrenchDeep", "Deep Trench", "trdf", 200, 20, 20), ("A0BaBaTrenchDeepCover", "Deep Covered Trench", "trdc", 180, 24, 22)]
    ids = []
    for (sid, nm, key, hp, bp, bpts) in new:
        e = dict(wall)
        e.update({"id": sid, "name": nm, "structureModel": names[key], "hitpoints": hp, "armour": 8, "thermal": 6, "buildPower": bp, "buildPoints": bpts, "strength": "MEDIUM", "height": 1})
        st[sid] = e; ids.append(sid)
    pit_base = dict(st["A0BaBaMortarPit"])
    for k in ("weapons", "sensorID"): pit_base.pop(k, None)
    for (sid, nm, mdl, hp, bp) in (("A0BaBaPitSquare", "Sandbag Pit", "pitsq.pie", 220, 14), ("A0BaBaPitHex", "Hex Pit", "pithx.pie", 220, 14),
                                   ("A0BaBaPitSquareDeep", "Deep Sandbag Pit", "pitsq_d.pie", 260, 22), ("A0BaBaPitHexDeep", "Deep Hex Pit", "pithx_d.pie", 260, 22)):
        e = dict(pit_base)
        e.update({"id": sid, "name": nm, "structureModel": [mdl], "hitpoints": hp, "armour": 10, "thermal": 8, "buildPower": bp, "buildPoints": bp, "strength": "MEDIUM", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 1})
        st[sid] = e; ids.append(sid)
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
    for i in ids:
        if i not in res: res.append(i)
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Graeben: 16 Modelle, Gruben: 4 Modelle, Strukturen:", ", ".join(ids))
