"""mdwall.py OUT [--preview DIR] - (Wunsch 28.11. 19:15-19:17 "ein 3D-Modell von den Betonmauern (die mit den gelb-schwarzen
Sicherheitsstreifen) ... sehr exaktes 1:1 Modell ... Texturen selber auftragen" / "Es gibt gar keine zerstoerte Version ... aber alle
Verbindungsstuecke" / Rodin "schwammig wie Teig ... Bau es besser selber"; 20:17 Korrektur nach dem Spielbild: "keine Vor- und
Rueckseite, beide sind gleich", beide Seiten schraeg, Stuetzpfeiler noch schraeger und reliefartig (wenig Abstand am Boden), Nischen
dunkler fast dunkelgruen, Beton nicht metallisch, Bruestung/Streifen korrigieren, Gang weniger tief, keine Erde, nur die WZ-Stuecke).

Nachbau der Mayday-Betonmauer (Vorlage: Mayday-Sprites g65 196-201 = gerade X, gerade Y und die vier Ecken; nur zum Abmessen,
nichts davon im Paket) als WZ-Mauersatz wie A0HardcreteMk1Wall: gerade, Kreuz, T-Stueck, Ecke.
Querschnitt symmetrisch (abgemessen in der Mayday-Projektion 2:1, X -> (32,16), Y -> (-32,16), Hoehe 39 px je Kachel):
  zwei Kronen (oben flach, je 0.113 breit) mit einem Gang dazwischen (0.156 breit, 0.15 tief, Boden braun), Aussenseiten schraeg; oben an
  jeder Aussenseite das gelb-schwarze Warnband, darunter ein glattes Band, dann Pfeiler und Nischen als flaches Relief: Nischen trapezfoermig
  wie im Sprite (unten 0.245 breit, oben 0.14, oben gerade; Masse per Bildvergleich mit Sprite 196/197 gefunden), unten buendig mit den
  Pfeilern, oben 0.03 tief, dunkel graugruen; 3 je Kachel. Davor auf beiden Seiten ein niedriger blaugrauer Zaun (Pfosten alle 0.25,
  Rauten-Draht) an der Kachelgrenze. Ecken auf Gehrung: aussen bilden die beiden Flaechen einen Eckpfeiler, innen laeuft die Nische in die
  Ecke (wie Sprite 200). T und Kreuz: die Gaenge gehen ineinander ueber. Offene Enden mit Stirnflaeche.
Textur page-1430-mdwall.png: Beton der WZ-Mauer (blwallh, Rillen entfernt, nahtlos gelegt: mdwall_wzbeton.png), Helligkeit und Koernung
nach dem Sprite (Pfeiler ~157, Nischen ~68, Krone ~143 im Licht), Nischen dunkel graugruen mit Schatten oben, Warnstreifen mit Abrieb.
Neues Bauwerk A0MaydayWall (Werte/Forschung wie die Hardcrete-Mauer)."""
import sys, os, json, math, re
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # mdlib (Ruinen-Werkzeuge)

OUT = sys.argv[1]
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
PAGE = "page-1430-mdwall.png"
SID = "A0MaydayWall"
NAMES = ["mdwallh.pie", "mdwallx.pie", "mdwallt.pie", "mdwalll.pie"]   # Reihenfolge wie A0HardcreteMk1Wall: gerade, Kreuz, T, Ecke
POSTNAME = "mdgatepost.pie"                                               # (28.11.) Torpfeiler
POSTRUIN = "mdgatepost_r.pie"                                             # seine Truemmer (Engine modruin: Merkmal ModRuin_M_A0MaydayGatePost)
GATENAMES = ["mdgateh.pie", "mdgatex.pie", "mdgatet.pie", "mdgatel.pie"]   # Tor: gerade, Kreuz, T, Ecke (wie A0HardcreteMk1Gate)
GID, PID = "A0MaydayGate", "A0MaydayGatePost"

# ---------------------------------------------------------------- Querschnitt (v = Abstand von der Mauermitte, h = Hoehe; Kachel = 1)
H = 0.462          # Krone
A = 0.191          # Aussenkante der Krone
C = 0.078          # Gang: halbe Breite
D = 0.15           # Gang: Tiefe
BP = 0.330         # Pfeiler-Fuss
ZS = 0.401         # Unterkante Warnband
ZAP = 0.347        # Oberkante der Nischen
PITCH = 1.0 / 3.0  # Pfeiler bei 1/6 + k/3 (an der Kachelgrenze ein halber), Nischen bei k/3
RWB = 0.245        # Nische unten breit (Trapez wie im Sprite, angepasst an Sprite 196/197) ...
RWT = 0.140        # ... oben schmal (Pfeiler oben breit, unten schmal)
DB = 0.000         # Nischentiefe unten (am Boden buendig mit den Pfeilern) ...
DT = 0.030         # ... oben tiefer
MARG = 0.025       # Mindestabstand Nische - Gehrung
FV = 0.5           # Zaun (Kachelgrenze)
FH = 0.18          # Pfostenhoehe
WIRES = (0.05, 0.13)


def vp(h):
    """Pfeiler-Ebene (auch Band und Warnband)"""
    return A + (BP - A) * (1.0 - h / H)


def vr(h):
    """Nischen-Rueckwand: unten fast buendig mit den Pfeilern, oben tief"""
    return vp(h) - (DB + (DT - DB) * h / ZAP)


# ---------------------------------------------------------------- Texturseite 1024 x 1024 (512 px je Kachel)
TEX = 1024
TEXH = 2048        # (28.11.) untere Haelfte: Torpfeiler und Tor (eine Seite fuer den ganzen Mauersatz)
REG = {"face": (0, 0, 1024, 256), "recess": (0, 256, 1024, 256), "stripe": (0, 512, 1024, 64), "top": (0, 576, 1024, 64),
       "inner": (0, 640, 1024, 96), "floor": (0, 736, 1024, 64), "side": (0, 800, 512, 128), "end": (512, 800, 384, 224),
       "post": (896, 800, 64, 64), "wire": (960, 800, 64, 64),
       # Torpfeiler / Tor
       "block": (0, 1024, 1024, 384), "door": (0, 1408, 256, 384), "steel": (256, 1408, 768, 256), "rail": (256, 1664, 768, 64),
       "steelend": (256, 1728, 128, 128), "lampb": (384, 1728, 64, 64), "lampw": (448, 1728, 32, 32), "blue": (480, 1728, 32, 32),
       "pfloor": (512, 1728, 256, 128), "soot": (0, 1856, 512, 192)}


def uv(mat, u, v):
    x0, y0, w, h = REG[mat]
    u = min(max(u, 0.0), 1.0); v = min(max(v, 0.0), 1.0)
    return ((x0 + 2 + u * (w - 4)) / TEX, (y0 + 2 + v * (h - 4)) / TEXH)


def ulong(uf):
    """Laengs-Koordinate (Kachelmitte = 0, eine Kachel = 1) -> u im 2-Kachel-Bereich"""
    return 0.5 + uf / 2.0


# ---------------------------------------------------------------- Netz (Plan: x Osten, z Norden, h Hoehe; PIE: x, y = h, z)
def pie(v):
    return (v[0], v[2], v[1])


class Mesh:
    def __init__(self):
        self.tris = []

    def tri(self, a, b, c, ta, tb, tc, out=None):
        a, b, c = tuple(map(float, a)), tuple(map(float, b)), tuple(map(float, c))
        if out is not None:
            n = np.cross(np.subtract(pie(b), pie(a)), np.subtract(pie(c), pie(a)))
            if float(np.dot(n, pie(out))) < 0: b, c, tb, tc = c, b, tc, tb
        self.tris.append(((a, b, c), (ta, tb, tc)))

    def quad(self, a, b, c, d, ta, tb, tc, td, out=None):
        self.tri(a, b, c, ta, tb, tc, out); self.tri(a, c, d, ta, tc, td, out)

    def both(self, a, b, c, d, ta, tb, tc, td):
        self.tri(a, b, c, ta, tb, tc); self.tri(a, c, d, ta, tc, td)
        self.tri(a, c, b, ta, tc, tb); self.tri(a, d, c, ta, td, tc)


def earclip(poly):
    """Ohrenschneiden fuer ein einfaches Polygon (Liste (x, y)) -> Index-Dreiecke"""
    idx = list(range(len(poly)))
    area = sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))
    ccw = area > 0
    out = []
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    guard = 0
    while len(idx) > 3 and guard < 5000:
        guard += 1
        found = False
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = poly[i0], poly[i1], poly[i2]
            cr = cross(a, b, c)
            if (cr <= 1e-12) if ccw else (cr >= -1e-12): continue
            inside = False
            for j in idx:
                if j in (i0, i1, i2): continue
                p = poly[j]
                d1, d2, d3 = cross(a, b, p), cross(b, c, p), cross(c, a, p)
                if ccw and d1 >= -1e-12 and d2 >= -1e-12 and d3 >= -1e-12: inside = True; break
                if not ccw and d1 <= 1e-12 and d2 <= 1e-12 and d3 <= 1e-12: inside = True; break
            if inside: continue
            out.append((i0, i1, i2)); idx.pop(k); found = True; break
        if not found: break
    if len(idx) == 3: out.append(tuple(idx))
    return out


# ---------------------------------------------------------------- Laufwege
def seg_info(path):
    P = [np.array(p, float) for p in path]
    segs = []
    for a, b in zip(P[:-1], P[1:]):
        L = float(np.linalg.norm(b - a)); d = (b - a) / L
        segs.append((a, b, L, d, np.array([-d[1], d[0]])))
    return P, segs


def miter_points(path, sign, v):
    """versetzter Linienzug im Abstand v zur Seite sign (+1 links, -1 rechts), Ecken auf Gehrung"""
    P, segs = seg_info(path)
    out = []
    for i, p in enumerate(P):
        if i == 0: m = segs[0][4]
        elif i == len(P) - 1: m = segs[-1][4]
        else:
            n1, n2 = segs[i - 1][4], segs[i][4]; m = (n1 + n2) / (1.0 + float(np.dot(n1, n2)))
        out.append(p + sign * m * v)
    return out


def turn(d1, d2):
    return d1[0] * d2[1] - d1[1] * d2[0]


HALF = [(0.0, H - D), (C, H - D), (C, H), (A, H)]
HALF_MAT = ["floor", "inner", "top"]


def sweep_half(M, path, sign):
    """Gangboden, Gangwand, Krone einer Seite entlang path"""
    P, segs = seg_info(path)
    rows = [miter_points(path, sign, v) for (v, h) in HALF]
    for k, mat in enumerate(HALF_MAT):
        (v0, h0), (v1, h1) = HALF[k], HALF[k + 1]
        for i, (a, b, L, d, nl) in enumerate(segs):
            udir = -sign * d
            out = (-sign * nl[0], -sign * nl[1], 0.0) if mat == "inner" else (0.0, 0.0, 1.0)
            def T(q, vv, hh, mat=mat, udir=udir):
                u = ulong(float(np.dot(q, udir)))
                if mat == "floor": return uv(mat, u, vv / C)
                if mat == "top": return uv(mat, u, (vv - C) / (A - C))
                return uv(mat, u, (H - hh) / D)
            A0, A1, B0, B1 = rows[k][i], rows[k + 1][i], rows[k][i + 1], rows[k + 1][i + 1]
            M.quad((*A0, h0), (*B0, h0), (*B1, h1), (*A1, h1), T(A0, v0, h0), T(B0, v0, h0), T(B1, v1, h1), T(A1, v1, h1), out=out)


def outline(kind, sc, S0, S1, vf):
    """Umriss einer Nische auf der Ebene vf (vp = Pfeiler-Ebene, vr = Rueckwand), von unten links nach unten rechts: Trapez (unten breit,
    oben schmal, oben gerade) wie im Sprite; 'cend'/'cstart' = Nische bis in die Innenecke (Gehrung)"""
    if kind == "full":
        return [(sc - RWB / 2, 0.0), (sc - RWT / 2, ZAP), (sc + RWT / 2, ZAP), (sc + RWB / 2, 0.0)]
    if kind == "cend":
        return [(sc - RWB / 2, 0.0), (sc - RWT / 2, ZAP), (S1(vf(ZAP)), ZAP), (S1(vf(0.0)), 0.0)]
    return [(S0(vf(0.0)), 0.0), (S0(vf(ZAP)), ZAP), (sc + RWT / 2, ZAP), (sc + RWB / 2, 0.0)]


def face_relief(M, path, sign, info=None):
    """Aussenseite einer Seite: Warnband, Band, Pfeiler und Nischen je gerader Abschnitt (an Ecken auf Gehrung beschnitten;
    an Innenecken laeuft die letzte Nische bis in die Ecke - wie Sprite 200)"""
    P, segs = seg_info(path)
    n = len(segs)
    for i, (p0, p1, L, d, nl) in enumerate(segs):
        out = sign * nl
        udir = -sign * d
        ks = ke = 0.0
        sin_ = ein_ = False
        if i > 0:
            sin_ = (turn(segs[i - 1][3], d) > 0) == (sign > 0); ks = 1.0 if sin_ else -1.0
        if i < n - 1:
            ein_ = (turn(d, segs[i + 1][3]) > 0) == (sign > 0); ke = -1.0 if ein_ else 1.0
        S0 = lambda v, ks=ks: ks * v
        S1 = lambda v, ke=ke, L=L: L + ke * v
        def P3(s, h, v, p0=p0, d=d, out=out): q = p0 + d * s + out * v; return (q[0], q[1], h)
        def UF(s, v, p0=p0, d=d, out=out, udir=udir): return float(np.dot(p0 + d * s + out * v, udir))
        nface = (out[0], out[1], (BP - A) / H)            # nach aussen und oben
        nrec = (out[0], out[1], (BP - A) / H + (DT - DB) / ZAP)
        # Warnband
        q = [(S0(vp(ZS)), ZS), (S1(vp(ZS)), ZS), (S1(vp(H)), H), (S0(vp(H)), H)]
        pts = [P3(s, h, vp(h)) for s, h in q]
        tx = [uv("stripe", ulong(UF(s, vp(h))), (H - h) / (H - ZS)) for s, h in q]
        M.quad(*pts, *tx, out=nface)
        # Nischen an festen Stellen (Mitte bei k/3, ueber Kachelgrenzen fortlaufend)
        p0d = float(np.dot(p0, d))
        V4 = (vp(0), vp(ZAP), vr(0), vr(ZAP))
        ops = []; have_end = have_start = False
        WMAX = max(RWB, RWT)
        for k in range(-8, 9):
            sc = k * PITCH - p0d
            okl = all(sc - WMAX / 2 - MARG >= S0(v) - 1e-9 for v in V4); okr = all(sc + WMAX / 2 + MARG <= S1(v) + 1e-9 for v in V4)
            if okl and okr: ops.append(("full", sc))
            elif okl and ein_ and not have_end and sc - RWT / 2 + 0.02 <= S1(vp(ZAP)) and sc - RWB / 2 + 0.02 <= S1(vp(0.0)):
                ops.append(("cend", sc)); have_end = True
            elif okr and sin_ and not have_start and sc + RWT / 2 - 0.02 >= S0(vp(ZAP)) and sc + RWB / 2 - 0.02 >= S0(vp(0.0)):
                ops.append(("cstart", sc)); have_start = True
        ops.sort(key=lambda o: o[1])
        if info is not None: info.append(len(ops))
        # Pfeiler-Ebene unterhalb des Warnbands, mit den Nischen als Aussparungen am Boden
        poly = []
        if ops and ops[0][0] == "cstart": poly += outline("cstart", ops[0][1], S0, S1, vp)[1:]
        else: poly.append((S0(vp(0)), 0.0))
        for kind, sc in ops:
            if kind == "full": poly += outline(kind, sc, S0, S1, vp)
        if ops and ops[-1][0] == "cend": poly += outline("cend", ops[-1][1], S0, S1, vp)[:-1]
        else: poly.append((S1(vp(0)), 0.0))
        poly += [(S1(vp(ZS)), ZS), (S0(vp(ZS)), ZS)]
        for a, b, c in earclip(poly):
            pp = [P3(poly[j][0], poly[j][1], vp(poly[j][1])) for j in (a, b, c)]
            tt = [uv("face", ulong(UF(poly[j][0], vp(poly[j][1]))), 1.0 - poly[j][1] / 0.5) for j in (a, b, c)]
            M.tri(*pp, *tt, out=nface)
        # Nischen: Rueckwand und Laibungen (Pfeilerseiten, Oberseite)
        for kind, sc in ops:
            olp = outline(kind, sc, S0, S1, vp); olr = outline(kind, sc, S0, S1, vr)
            for a, b, c in earclip(olr):
                pp = [P3(olr[j][0], olr[j][1], vr(olr[j][1])) for j in (a, b, c)]
                tt = [uv("recess", ulong(UF(olr[j][0], vr(olr[j][1]))), 1.0 - olr[j][1] / 0.5) for j in (a, b, c)]
                M.tri(*pp, *tt, out=nrec)
            smid = sum(p[0] for p in olp) / len(olp)
            cen = np.array(P3(smid, ZAP * 0.4, (vp(ZAP * 0.4) + vr(ZAP * 0.4)) / 2))
            nseg = len(olp) - 1
            for j in range(nseg):
                if kind == "cend" and j == nseg - 1: continue          # Kante in der Gehrung: dort geht die Nische um die Ecke
                if kind == "cstart" and j == 0: continue
                (sa, ha), (sb, hb) = olp[j], olp[j + 1]
                (ta_, ha2), (tb_, hb2) = olr[j], olr[j + 1]
                fa, fb, ra, rb = P3(sa, ha, vp(ha)), P3(sb, hb, vp(hb)), P3(ta_, ha2, vr(ha2)), P3(tb_, hb2, vr(hb2))
                mid = (np.array(fa) + np.array(fb) + np.array(ra) + np.array(rb)) / 4
                du = j / nseg
                M.quad(fa, fb, rb, ra, uv("side", du, 0.1), uv("side", du + 1.0 / nseg, 0.1), uv("side", du + 1.0 / nseg, 0.9),
                       uv("side", du, 0.9), out=tuple(cen - mid))


CAP = [(-BP, 0.0), (-A, H), (-C, H), (-C, H - D), (C, H - D), (C, H), (A, H), (BP, 0.0)]


def cap(M, e, edir):
    """Stirnflaeche am offenen Ende e (Kachelkante), edir zeigt nach aussen"""
    e = np.array(e, float); edir = np.array(edir, float); w = np.array([-edir[1], edir[0]])
    for a, b, c in earclip(CAP):
        pp = [(*(e + w * CAP[j][0]), CAP[j][1]) for j in (a, b, c)]
        tt = [uv("end", 0.5 + CAP[j][0] * 0.75, 1.0 - CAP[j][1] / 0.5) for j in (a, b, c)]
        M.tri(*pp, *tt, out=(edir[0], edir[1], 0.0))


def post(M, q):
    w = 0.018
    c = [(q[0] - w, q[1] - w), (q[0] + w, q[1] - w), (q[0] + w, q[1] + w), (q[0] - w, q[1] + w)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        nrm = ((a[0] + b[0]) / 2 - q[0], (a[1] + b[1]) / 2 - q[1], 0.0)
        M.quad((*a, 0.0), (*b, 0.0), (*b, FH), (*a, FH), uv("post", 0, 1), uv("post", 1, 1), uv("post", 1, 0), uv("post", 0, 0), out=nrm)
    M.quad((*c[0], FH), (*c[1], FH), (*c[2], FH), (*c[3], FH), uv("post", 0, 0), uv("post", 1, 0), uv("post", 1, 1), uv("post", 0, 1), out=(0, 0, 1))


def wire(M, a, b, out):
    """Draht als schmales, schraeg gestelltes Band (von oben und von der Seite sichtbar), beidseitig"""
    a = np.array(a, float); b = np.array(b, float)
    o = np.array([out[0], out[1], 0.0]) * 0.009; up = np.array([0, 0, 1.0]) * 0.009
    t0, t1 = uv("wire", 0.2, 0.5), uv("wire", 0.8, 0.5)
    M.both(a - o - up, b - o - up, b + o + up, a + o + up, t0, t1, t1, t0)


def fence_run(M, path, sign, posts):
    P, segs = seg_info(path)
    pts = miter_points(path, sign, FV)
    for i, (p0, p1, L, d, nl) in enumerate(segs):
        A_, B_ = pts[i], pts[i + 1]
        ln = float(np.dot(B_ - A_, d))
        if ln <= 1e-6: continue                         # Innenecke: der Zaun der Nachbarkacheln trifft sich an der Kachelecke
        out = sign * nl
        ax = 0 if abs(d[0]) > 0.5 else 1
        lo, hi = sorted((A_[ax], B_[ax]))
        for k in range(int(math.ceil(lo / 0.25 - 1e-6)), int(math.floor(hi / 0.25 + 1e-6)) + 1):
            q = A_.copy(); q[ax] = k * 0.25
            key = (round(q[0], 3), round(q[1], 3))
            if key in posts: continue
            posts.add(key); post(M, q)
        for hh in WIRES:
            wire(M, (*A_, hh), (*B_, hh), out)
        for ph in (0, 1):                                # zwei gegenlaeufige Zickzack-Draehte = Rauten
            zp = []
            for k in range(int(math.ceil(lo / 0.0625 - 1e-6)), int(math.floor(hi / 0.0625 + 1e-6)) + 1):
                q = A_.copy(); q[ax] = k * 0.0625
                zp.append((*q, WIRES[(k + ph) % 2]))
            for a, b in zip(zp[:-1], zp[1:]):
                wire(M, a, b, out)


# ---------------------------------------------------------------- die vier Stuecke
ARMS = {"W": (-0.5, 0.0), "E": (0.5, 0.0), "N": (0.0, 0.5), "S": (0.0, -0.5)}


def piece(runs, ends, info=None):
    M = Mesh(); posts = set()
    for path, sign in runs:
        sweep_half(M, path, sign)
        face_relief(M, path, sign, info)
        fence_run(M, path, sign, posts)
    for k in ends:
        e = ARMS[k]; cap(M, e, (e[0] * 2, e[1] * 2))
    return M


def build_pieces(info=None):
    W, E, N, S, O = ARMS["W"], ARMS["E"], ARMS["N"], ARMS["S"], (0.0, 0.0)
    straight = piece([([W, E], 1), ([W, E], -1)], "WE", info)
    cross = piece([([W, O, N], 1), ([N, O, E], 1), ([E, O, S], 1), ([S, O, W], 1)], "WENS", info)   # vier Innenecken
    tee = piece([([W, E], -1), ([W, O, N], 1), ([N, O, E], 1)], "WEN", info)                       # Abzweig nach Norden (+z)
    corner = piece([([W, O, N], 1), ([W, O, N], -1)], "WN", info)                                  # Ecke West + Nord: innen links, aussen rechts
    return [straight, cross, tee, corner]


# ---------------------------------------------------------------- Torpfeiler und Tor (28.11. 21:49 "Die Torsegmente auch machen")
# Torpfeiler = Mayday-Sprites g65 202-205 (dieselbe Form in vier Drehungen): abgeschraegter Betonblock, an einer Seite laeuft die Mauer
# hinein (Stummel), gegenueber die Tuerseite mit Schlitz und zwei blauen Lampen, oben Rand mit zwei Mulden und Lampe in der Mitte.
# Masse per Umriss-Vergleich mit allen vier Sprites (Schnittmenge/Vereinigung 0.86; die Sprites zeichnen den Mauerstummel bis in das
# Nachbarfeld - im Spiel liefert ihn das Mauerstueck daneben). Lokal: Mauer bei -x, Tor bei +x (Engine: Stats "wallPost" dreht ihn).
PX = dict(xa=-0.32, xb=0.351, ta=-0.086, tb=0.287, bz=0.659, tz=0.307, ht=0.663)
GT = 0.125         # Torblatt halbe Dicke (Schiene im Mayday-Bild ~0.25 breit)
GH = 0.45          # Torblatt-Hoehe (knapp unter der Mauerkrone)
GX = 0.20          # Torblatt ragt so weit in die Nachbarfelder (bis in die Tuernut des Pfeilers)


def boxm(M, x0, x1, z0, z1, h0, h1, mat, top=None):
    c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        M.quad((*a, h0), (*b, h0), (*b, h1), (*a, h1), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0),
               out=((a[0] + b[0]) / 2 - (x0 + x1) / 2, (a[1] + b[1]) / 2 - (z0 + z1) / 2, 0))
    tm = top or mat
    M.quad(*[(*q, h1) for q in c], uv(tm, 0, 0), uv(tm, 1, 0), uv(tm, 1, 1), uv(tm, 0, 1), out=(0, 0, 1))


def gatepost_mesh():
    M = Mesh(); posts = set()
    xa, xb, ta, tb, bz, tz, ht = (PX[k] for k in ("xa", "xb", "ta", "tb", "bz", "tz", "ht"))
    B = [(xa, -bz), (xb, -bz), (xb, bz), (xa, bz)]
    T = [(ta, -tz), (tb, -tz), (tb, tz), (ta, tz)]
    for k in range(4):                                      # vier Schraegen
        a, b = B[k], B[(k + 1) % 4]; c, d = T[(k + 1) % 4], T[k]
        L = math.hypot(b[0] - a[0], b[1] - a[1]); off = 0.1 * k
        M.quad((*a, 0.0), (*b, 0.0), (*c, ht), (*d, ht), uv("block", off, 1), uv("block", off + L / 1.45, 1),
               uv("block", off + L / 1.45 - 0.05, 0), uv("block", off + 0.05, 0), out=((a[0] + b[0]) / 2 - (xa + xb) / 2, (a[1] + b[1]) / 2, 0.3))
    # Deckel: Rand, Steg mit Lampe in der Mitte, zwei Mulden
    rw, bd, lx = 0.05, 0.05, (ta + tb) / 2
    def rect_top(x0, x1, z0, z1):
        M.quad((x0, z0, ht), (x1, z0, ht), (x1, z1, ht), (x0, z1, ht), uv("top", (x0 - ta) / 1.2, 0.1), uv("top", (x1 - ta) / 1.2, 0.1),
               uv("top", (x1 - ta) / 1.2, 0.9), uv("top", (x0 - ta) / 1.2, 0.9), out=(0, 0, 1))
    rect_top(ta, ta + rw, -tz, tz); rect_top(tb - rw, tb, -tz, tz)
    rect_top(ta + rw, tb - rw, -tz, -tz + rw); rect_top(ta + rw, tb - rw, tz - rw, tz)
    rect_top(lx - 0.045, lx + 0.045, -tz + rw, tz - rw)
    for (x0, x1) in ((ta + rw, lx - 0.045), (lx + 0.045, tb - rw)):
        z0, z1 = -tz + rw, tz - rw
        c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        for k in range(4):
            a, b = c[k], c[(k + 1) % 4]
            M.quad((*a, ht), (*b, ht), (*b, ht - bd), (*a, ht - bd), uv("inner", 0, 0), uv("inner", 0.3, 0), uv("inner", 0.3, 1), uv("inner", 0, 1),
                   out=((x0 + x1) / 2 - (a[0] + b[0]) / 2, -(a[1] + b[1]) / 2, 0))
        M.quad(*[(*q, ht - bd) for q in c], uv("pfloor", 0, 0), uv("pfloor", 1, 0), uv("pfloor", 1, 1), uv("pfloor", 0, 1), out=(0, 0, 1))
    boxm(M, lx - 0.022, lx + 0.022, -0.022, 0.022, ht - 0.01, ht + 0.085, "lampb")       # Lampenmast
    boxm(M, lx - 0.034, lx + 0.034, -0.034, 0.034, ht + 0.085, ht + 0.125, "lampw", "lampb")   # Leuchtkopf
    # Tuerseite (+x): Tuer mit Schlitzen, zwei blaue Lampen
    def fx(hh): return xb + (tb - xb) * hh / ht + 0.004
    nd = (1.0, 0.0, (xb - tb) / ht)
    dh = 0.55
    M.quad((fx(0), -0.10, 0.0), (fx(0), 0.10, 0.0), (fx(dh), 0.10, dh), (fx(dh), -0.10, dh), uv("door", 0, 1), uv("door", 1, 1), uv("door", 1, 0),
           uv("door", 0, 0), out=nd)
    for zc in (-0.21, 0.21):
        x0 = fx(0.30)
        boxm(M, x0 - 0.01, x0 + 0.018, zc - 0.022, zc + 0.022, 0.28, 0.325, "blue")
    # Scheinwerfer unten an den Langseiten
    for sz in (-1, 1):
        zc = sz * (bz - 0.01)
        boxm(M, -0.03, 0.03, zc - 0.02, zc + 0.02, 0.0, 0.05, "lampw", "lampb")
    # Mauerstummel bis in den Block, Zaun nur vor dem Block
    path = [(-0.5, 0.0), (ta + 0.02, 0.0)]
    for sg in (1, -1):
        sweep_half(M, path, sg)
        face_relief(M, path, sg)
        fence_run(M, [(-0.5, 0.0), (xa, 0.0)], sg, posts)
    return M


def gate_mesh(arms):
    """Torblatt (Stahl, oben Warnband) - gerade/T/Ecke/Kreuz wie die Mauer; versinkt im Spiel bis auf die Oberkante (= die Schiene
    mit Bolzen zwischen den Pfeilern im Mayday-Bild). Jeder Arm ragt GX in das Nachbarfeld (etwas schmaler und niedriger)."""
    M = Mesh(); t = GT
    D = {"E": (1, 0), "N": (0, 1), "W": (-1, 0), "S": (0, -1)}
    order = [k for k in ("E", "N", "W", "S") if k in arms]
    # Umriss der Vereinigung (gegen den Uhrzeigersinn): fuer jede Richtung (E, N, W, S) Arm oder Seitenkante
    poly = []
    for k in ("E", "N", "W", "S"):
        dx, dz = D[k]; px, pz = -dz, dx                        # links von der Richtung
        if k in arms:
            poly += [(dx * 0.5 - px * t, dz * 0.5 - pz * t), (dx * 0.5 + px * t, dz * 0.5 + pz * t)]
        # Ecke zwischen k und der naechsten Richtung
        nk = {"E": "N", "N": "W", "W": "S", "S": "E"}[k]
        ndx, ndz = D[nk]
        poly.append(((dx + ndx) * t, (dz + ndz) * t))
    # doppelte/kollineare Punkte heraus
    clean = []
    for q in poly:
        if not clean or math.hypot(q[0] - clean[-1][0], q[1] - clean[-1][1]) > 1e-9: clean.append(q)
    if math.hypot(clean[0][0] - clean[-1][0], clean[0][1] - clean[-1][1]) < 1e-9: clean.pop()
    poly = clean
    def side(a, b, h1, mat="steel"):
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        if L < 1e-9: return
        # (29.11.) u laeuft in Laufrichtung der Kante (= von aussen gesehen nach rechts, Umriss gegen den Uhrzeigersinn):
        # u = (Position auf der Laufachse + 0.7) / 1.4 -> immer 0..1, ungespiegelt; vorher a.x + a.z -> u > 1 = gedehnte Streifen links
        tx, tz = (b[0] - a[0]) / L, (b[1] - a[1]) / L
        u0 = (a[0] * tx + a[1] * tz + 0.7) / 1.4; u1 = u0 + L / 1.4
        nrm = (b[1] - a[1], -(b[0] - a[0]), 0.0)
        M.quad((*a, 0.0), (*b, 0.0), (*b, h1), (*a, h1), uv(mat, u0, 1), uv(mat, u1, 1), uv(mat, u1, 0), uv(mat, u0, 0), out=nrm)
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]
        side(a, b, GH)
    for a, b, c in earclip(poly):
        pp = [(*poly[j], GH) for j in (a, b, c)]
        tt = [uv("rail", (poly[j][0] + 0.7) / 1.4, 0.5 + poly[j][1] / 0.25) if ("E" in arms or "W" in arms) else
              uv("rail", (poly[j][1] + 0.7) / 1.4, 0.5 - poly[j][0] / 0.25) for j in (a, b, c)]
        M.tri(*pp, *tt, out=(0, 0, 1))
    # Verlaengerungen in die Nachbarfelder
    for k in arms:
        dx, dz = D[k]; t2 = t - 0.005; h2 = GH - 0.01
        if dx:
            x0, x1 = sorted((dx * 0.5, dx * (0.5 + GX))); z0, z1 = -t2, t2
        else:
            z0, z1 = sorted((dz * 0.5, dz * (0.5 + GX))); x0, x1 = -t2, t2
        c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        for j in range(4):
            a, b = c[j], c[(j + 1) % 4]
            side(a, b, h2)
        if dx:
            tt = [uv("rail", (q[0] + 0.7) / 1.4, 0.5 + q[1] / 0.25) for q in c]
        else:
            tt = [uv("rail", (q[1] + 0.7) / 1.4, 0.5 - q[0] / 0.25) for q in c]
        M.quad(*[(*q, h2) for q in c], *tt, out=(0, 0, 1))
    return M


def build_gate_pieces():
    return [gate_mesh("WE"), gate_mesh("WENS"), gate_mesh("WEN"), gate_mesh("WN")]


# ---------------------------------------------------------------- Textur
def pnoise(h, w, cy, cx, seed):
    """periodisches Wertrauschen (kachelbar): cy x cx Gitterzellen ueber h x w"""
    r = np.random.RandomState(seed); g = r.rand(max(cy, 1), max(cx, 1)); cy, cx = g.shape
    ys = np.arange(h) * cy / h; xs = np.arange(w) * cx / w
    y0 = np.floor(ys).astype(int); x0 = np.floor(xs).astype(int)
    fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    y1 = (y0 + 1) % cy; x1 = (x0 + 1) % cx; y0 = y0 % cy; x0 = x0 % cx
    a = g[np.ix_(y0, x0)]; b = g[np.ix_(y0, x1)]; c = g[np.ix_(y1, x0)]; d = g[np.ix_(y1, x1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def pfbm(h, w, seed, cells=(3, 8, 20, 48, 110), amps=(0.42, 0.28, 0.16, 0.09, 0.05)):
    """Wolkenrauschen, waagerecht kachelbar ueber w (w = eine Kachel), Zellen quadratisch"""
    return sum(a * (pnoise(h, w, int(round(c * h / w)) or 1, c, seed + i) - 0.5) for i, (c, a) in enumerate(zip(cells, amps)))


TEXSTYLE = "wz"      # (Wahl 28.11. 21:2x: B) "wz" = Beton der WZ-Mauer (blwallh, ohne Rillen) | "eigen" = selbst gemalt (koernig, Risse, Fugen); beide nach dem Sprite eingestellt
WZBETON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "mdwall_wzbeton.png")   # nahtlos gelegter Beton der WZ-Mauer ohne Rillen


def cracks(h, w, seed, n, lmin=12, lmax=70, dark=0.62):
    """feine Risse (Zufallspfade, waagerecht kachelbar), Lichtkante darunter"""
    r = np.random.RandomState(seed); m = np.ones((h, w))
    todo = [(r.rand() * w, r.rand() * h, r.rand() * 2 * math.pi, r.randint(lmin, lmax)) for _ in range(n)]
    while todo:
        x, y, ang, ln = todo.pop()
        for _ in range(ln):
            ang += r.normal(0, 0.32); x += math.cos(ang); y += math.sin(ang) * 0.8
            yi, xi = int(y), int(x) % w
            if not (0 <= yi < h): break
            m[yi, xi] *= dark
            if yi + 1 < h: m[yi + 1, xi] *= 1.05
            if r.rand() < 0.03 and ln > 20: todo.append((x, y, ang + r.choice([-1, 1]) * r.uniform(0.6, 1.3), int(ln * r.uniform(0.2, 0.5))))
    return m


def joints(h, w, seed, n, dark=0.84):
    """klitzekleine Fugen: kurze gerade Haarlinien mit Luecken"""
    r = np.random.RandomState(seed); m = np.ones((h, w))
    for _ in range(n):
        x0, y0, ln = r.randint(w), r.randint(h), r.randint(24, 140)
        horiz = r.rand() < 0.65
        for k in range(ln):
            if r.rand() < 0.08: continue                       # Luecke
            yi, xi = (y0, (x0 + k) % w) if horiz else (y0 + k, x0)
            if 0 <= yi < h: m[yi, xi] *= dark
    return m


_WZB = None


def wz_detail(h, w, seed):
    """Beton der WZ-Mauer als Musterkarte (Mittel 1), auf Kachelbreite w gezogen, je Bereich andere Zeilen"""
    global _WZB
    if _WZB is None: _WZB = np.asarray(Image.open(WZBETON).convert("RGB")).astype(float)
    src = _WZB
    sh = int(round(src.shape[0] * w / src.shape[1]))
    big = np.asarray(Image.fromarray(src.clip(0, 255).astype(np.uint8)).resize((w, sh), Image.BICUBIC)).astype(float)
    off = (seed * 37) % sh
    rows = [(off + i) % sh for i in range(h)]
    d = big[rows]
    return d / d.reshape(-1, 3).mean(0)


def concrete(h, w, base, seed, mott=0.22, grain=0.16, pores=0.006, blot=0.12, crack=1.0):
    """Beton nach TEXSTYLE, Helligkeit und Koernung nach dem Sprite (1 Sprite-Pixel = 1/32 Kachel = 16 Texel)"""
    base = np.array(base, float)[None, None, :]
    r = np.random.RandomState(seed + 7)
    n = pfbm(h, w, seed, cells=(3, 8, 16, 32, 64, 128), amps=(0.30, 0.22, 0.18, 0.26, 0.14, 0.06))
    def blobs(img, cnt, rmin, rmax, lo, hi):
        """Sprenkel in Sprite-Pixelgroesse (1/32 Kachel ~ 16 Texel): dunkle/helle Flecken wie die Pixel im Sprite"""
        for _ in range(cnt):
            cy, cx, rad = r.randint(h), r.randint(w), r.uniform(rmin, rmax)
            f = r.uniform(lo, hi)
            y0, y1 = max(0, int(cy - rad)), min(h, int(cy + rad) + 1)
            for xo in (0, -w, w):                                # waagerecht kachelbar
                x0, x1 = max(0, int(cx + xo - rad)), min(w, int(cx + xo + rad) + 1)
                if x1 <= x0 or y1 <= y0: continue
                yy, xx = np.mgrid[y0:y1, x0:x1]
                mk = (yy - cy) ** 2 + (xx - cx - xo) ** 2 <= rad * rad
                img[y0:y1, x0:x1][mk] *= f
    area = h * w / (512.0 * 256.0)
    if TEXSTYLE == "wz":
        d = wz_detail(h, w, seed)
        d = 1.0 + (d - 1.0) * 1.35                               # Kontrast wie im Sprite
        img = base * d * (1.0 + 0.10 * n)[..., None]
        img *= (1.0 + 0.22 * (r.rand(h, w) - 0.5))[..., None]   # feines Korn gegen die Unschaerfe der hochgezogenen Vorlage
        blobs(img, int(160 * area), 1.5, 4.0, 0.8, 0.92)
        return img
    oct_ = sum(a_ * 2.0 * (pnoise(h, w, max(1, int(round(c * h / w))), c, seed + 50 + k) - 0.5)
               for k, (c, a_) in enumerate(((3, 0.10), (8, 0.08), (16, 0.09), (32, 0.17), (64, 0.11), (128, 0.06))))
    img = base * (1.0 + oct_ * (mott / 0.22))[..., None]         # Flecken + Korn in Sprite-Pixelgroesse
    blobs(img, int(420 * area), 2.0, 7.0, 0.70, 0.90)            # dunkle Sprenkel
    blobs(img, int(220 * area), 1.5, 5.0, 1.06, 1.16)            # helle Sprenkel
    img *= (1.0 + grain * 1.6 * (r.rand(h, w) - 0.5))[..., None] # feines Korn
    sp = pnoise(h, w, int(round(14 * h / w)) or 1, 14, seed + 11)
    img *= (1.0 - blot * np.clip(sp - 0.62, 0, 1) * 3.0)[..., None]
    pm = r.rand(h, w)
    img[pm < pores * 2.5] *= 0.58                                # Poren
    img[(pm > 1 - pores * 1.6)] *= 1.2                           # helle Koerner
    cl = r.rand(h, w) < pores * 0.25
    for y, x in zip(*np.nonzero(cl)):
        img[max(0, y - 1):y + 2, max(0, x - 1):x + 2] *= 0.78   # kleine Ausbrueche
    if crack > 0:
        area = h * w / (512.0 * 256.0)
        img *= cracks(h, w, seed + 31, max(1, int(26 * area * crack)))[..., None]
        img *= joints(h, w, seed + 41, max(1, int(7 * area * crack)))[..., None]
    return img


def tile2(img):
    return np.concatenate([img, img], axis=1)


def make_texture():
    T = np.zeros((TEXH, TEX, 3), float); T[:] = (128, 126, 120)
    P = 512                                                    # Pixel je Kachel
    hh = (1.0 - (np.arange(256) + 0.5) / 256) * 0.5            # Hoehe je Zeile (Bereiche face/recess)
    xs = (np.arange(P) + 0.5) / P                              # Laengs-Koordinate in Kacheln, Nischenmitten bei k/3
    dd = np.abs(((xs + PITCH / 2) % PITCH) - PITCH / 2)        # Abstand zur naechsten Nischenmitte
    # Pfeiler-Ebene / Band (heller Beton), unten etwas Schmutz, leichter Schatten an den Nischenkanten und unter dem Warnband
    f = concrete(256, P, (195, 191, 181), 11)              # Helligkeit nach Sprite 196 (Pfeiler ~157 im Licht)
    dirt = np.clip((0.08 - hh) / 0.08, 0, 1)
    f *= (1.0 - 0.16 * dirt[:, None, None] * np.array([0.8, 1.0, 1.1])[None, None, :])
    wh = (RWB + (RWT - RWB) * np.clip(hh / ZAP, 0, 1))[:, None] / 2   # halbe Nischenbreite je Hoehe (Trapez)
    edge = np.clip(1.0 - np.abs(dd[None, :] - wh) / 0.018, 0, 1) * (dd[None, :] > wh)
    f *= (1.0 - 0.10 * edge * (hh[:, None] < ZAP + 0.01))[..., None]
    f *= (1.0 - 0.12 * np.clip(1.0 - (ZS - hh) / 0.012, 0, 1) * (hh < ZS))[:, None, None]
    T[0:256, :] = tile2(f)
    # Nischen: dunkel graugruen, Moos, Schatten unter dem Bogen und an den Seiten
    rc = concrete(256, P, (80, 85, 69), 21, mott=0.30, blot=0.18)
    moss = pnoise(256, P, 10, 20, 23)
    rc *= 1.0 + 0.10 * (moss[..., None] - 0.5) * np.array([0.6, 1.4, 0.4])[None, None, :]
    top = np.clip((hh - (ZAP - 0.09)) / 0.09, 0, 1) ** 1.5
    side = np.clip(1.0 - (wh - dd[None, :]) / 0.03, 0, 1) * (dd[None, :] <= wh)
    rc *= (1.0 - 0.22 * top[:, None] - 0.16 * side)[..., None]
    low = np.clip((0.16 - hh) / 0.16, 0, 1)                    # unten heller und braeunlich (Schmutz, Rost) wie im Sprite
    dirtc = concrete(256, P, (112, 104, 96), 24, mott=0.3)        # braeunlich-grauer Schmutz
    rc = rc * (1.0 - 0.6 * low[:, None, None]) + dirtc * 0.6 * low[:, None, None]
    T[256:512, :] = tile2(rc)
    # Warnband: gelb/schwarz schraeg, 5 Paare je Kachel, Abrieb und Schmutz
    hs, ws = 64, P
    yy, xx = np.mgrid[0:hs, 0:ws]
    ufac = (xx + 0.5) / ws; hgt = H - (yy + 0.5) / hs * (H - ZS)
    ph = (5.0 * (ufac + (H - hgt) * 1.05)) % 1.0
    band = ph < 0.5
    st = np.where(band[..., None], np.array([255, 206, 22], float), np.array([30, 26, 20], float))
    st *= (1.0 + 0.16 * pfbm(hs, ws, 41, cells=(8, 32, 64, 128), amps=(0.3, 0.3, 0.25, 0.15))[..., None])
    st *= (1.0 + 0.16 * (np.random.RandomState(44).rand(hs, ws) - 0.5))[..., None]
    wear = (pnoise(hs, ws, 6, 48, 42) + 0.35 * np.random.RandomState(43).rand(hs, ws)) > 1.0
    st[wear] = np.array([150, 146, 136.0]) * 0.9
    st *= (1.0 - 0.12 * (yy / hs) ** 2)[..., None]
    T[512:576, :] = tile2(st)
    # Krone oben
    T[576:640, :] = tile2(concrete(64, P, (224, 220, 208), 51, mott=0.16))   # Krone ~143 wie im Sprite
    # Gangwand (im Schatten, unten dunkler)
    gw = concrete(96, P, (125, 122, 113), 61, mott=0.16)
    gw *= (1.0 - 0.12 * ((np.arange(96) + 0.5) / 96) ** 1.3)[:, None, None]
    T[640:736, :] = tile2(gw)
    # Gangboden (dunkel, Schmutz)
    fl = concrete(64, P, (118, 88, 62), 71, mott=0.24, blot=0.2)   # braun (wie in der ersten Fassung - "das war gut so")
    fl *= (1.0 - 0.25 * ((np.arange(64) + 0.5) / 64) ** 2)[:, None, None]
    T[736:800, :] = tile2(fl)
    # Pfeilerseiten / Bogenunterseite
    T[800:928, 0:512] = concrete(128, 512, (138, 135, 126), 81, mott=0.14)
    # Stirnflaeche (dunkler Beton)
    T[800:1024, 512:896] = concrete(224, 384, (74, 68, 61), 91, mott=0.25)
    # Zaun: Pfosten dunkel blaugrau, Draht hell blaugrau
    T[800:864, 896:960] = np.array([64, 74, 96.0]) * (1 + 0.15 * pfbm(64, 64, 95)[..., None])
    T[800:864, 960:1024] = np.array([150, 166, 204.0])
    paint_gate(T)
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


def paint_gate(T):
    """(28.11.) Materialien fuer Torpfeiler und Tor in der unteren Haelfte"""
    def put(mat, img):
        x0, y0, w, h = REG[mat]; T[y0:y0 + h, x0:x0 + w] = img
    # Pfeiler-Flaechen: Beton wie die Pfeiler der Mauer, unten Schmutz, feine senkrechte Schlieren (wie im Sprite)
    h, w = REG["block"][3], REG["block"][2]
    b = concrete(h, w, (170, 166, 157), 111)                    # (Helligkeit nach Sprite 202-205: hell ~118, dunkel ~48)
    vv = ((np.arange(h) + 0.5) / h)[:, None]
    streak = pnoise(h, w, 2, 60, 113)
    b *= (1.0 - 0.07 * (streak[..., None] - 0.5) * 2)
    dirt = np.clip((vv - 0.78) / 0.22, 0, 1) ** 1.3
    dirtc = concrete(h, w, (122, 92, 70), 114, mott=0.3)             # rotbrauner Schmutz unten wie im Sprite
    b = b * (1.0 - 0.55 * dirt[..., None]) + dirtc * 0.55 * dirt[..., None]
    put("block", b)
    # Tuer: dunkler Stahl, zwei senkrechte Schlitze an den Raendern, waagerechte Fugen
    h, w = REG["door"][3], REG["door"][2]
    d = concrete(h, w, (128, 128, 126), 121, mott=0.12)          # Tuerblatt grau, an den Raendern zwei dunkle Schlitze (Sprite 203/205)
    xs = (np.arange(w) + 0.5) / w
    for c in (0.10, 0.90):
        d[:, np.abs(xs - c) < 0.06] *= 0.22
    d[: h // 30] *= 0.4
    put("door", d)
    # Torblatt: Stahl mit senkrechten Rippen, oben Warnband
    h, w = REG["steel"][3], REG["steel"][2]
    st = np.zeros((h, w, 3)); st[:] = (104, 106, 110)
    st *= (1.0 + 0.12 * pfbm(h, w, 131)[..., None]) * (1.0 + 0.10 * (np.random.RandomState(132).rand(h, w) - 0.5))[..., None]
    xs = (np.arange(w) + 0.5) / w * 1.4                       # Laenge in Kacheln (u 0..1 = 1.4 Kacheln)
    rib = (xs * 8) % 1.0
    st[:, rib < 0.06] *= 0.62; st[:, (rib >= 0.06) & (rib < 0.11)] *= 1.18
    yy, xx = np.mgrid[0:h, 0:w]
    band = yy < h * 0.16
    ph = ((xx / w * 1.4 * 10) + yy / h * 1.4) % 1.0
    st[band & (ph < 0.5)] = (232, 190, 30); st[band & (ph >= 0.5)] = (34, 30, 24)
    st[band] *= (1.0 + 0.12 * (np.random.RandomState(133).rand(int(band.sum())) - 0.5))[:, None]
    st[(yy >= h * 0.16) & (yy < h * 0.18)] *= 0.5
    st *= (1.0 - 0.22 * np.clip((yy / h - 0.85) / 0.15, 0, 1))[..., None]
    put("steel", st)
    # Oberkante (bei offenem Tor die Schiene im Boden): dunkel, eine Reihe runder Bolzen
    h, w = REG["rail"][3], REG["rail"][2]
    r = np.zeros((h, w, 3)); r[:] = (66, 68, 72)
    r *= (1.0 + 0.10 * pfbm(h, w, 141)[..., None])
    yy, xx = np.mgrid[0:h, 0:w]
    pitch = w / 1.4 / 8.0
    cx = (np.floor(xx / pitch) + 0.5) * pitch
    dd = np.hypot((xx - cx) / (w / 1.4), (yy - h / 2) / (h / 0.25))   # in Kacheln (Bereich = 1.4 x 0.25 Kacheln)
    rad = 0.022
    r[dd < rad] = (150, 152, 156); r[(dd >= rad) & (dd < rad * 1.3)] *= 0.55
    put("rail", r)
    put("steelend", np.ones((128, 128, 3)) * np.array([84, 86, 90.0]) * (1.0 + 0.1 * pfbm(128, 128, 151)[..., None]))
    put("lampb", np.ones((64, 64, 3)) * np.array([24, 24, 28.0]))
    put("lampw", np.ones((32, 32, 3)) * np.array([255, 250, 232.0]))
    put("blue", np.ones((32, 32, 3)) * np.array([80, 120, 255.0]))
    put("pfloor", concrete(128, 256, (96, 92, 86), 161, mott=0.2))
    import mdlib
    put("soot", mdlib.soot(192, 512, 171))


# ---------------------------------------------------------------- PIE
def write_pie(M, path):
    pts = []; idx = {}; polys = []; norms = []
    def vid(v):
        key = tuple(round(c * 128, 3) for c in v)
        if key not in idx: idx[key] = len(pts); pts.append(key)
        return idx[key]
    for (a, b, c), (ta, tb, tc) in M.tris:
        A_, B_, C_ = pie(a), pie(b), pie(c)
        n = np.cross(np.subtract(B_, A_), np.subtract(C_, A_)); ln = np.linalg.norm(n)
        if ln < 1e-12: continue
        n = n / ln
        i, j, k = vid(A_), vid(B_), vid(C_)
        if len({i, j, k}) < 3: continue
        polys.append((i, j, k, ta, tb, tc)); norms.append(n)
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    L += ["\t%s %s %s" % tuple(("%.3f" % c).rstrip("0").rstrip(".") for c in p) for p in pts]
    L.append("NORMALS %d" % len(polys))
    L += ["\t" + " ".join("%.4f %.4f %.4f" % tuple(n) for _ in range(3)) for n in norms]
    L.append("POLYGONS %d" % len(polys))
    for (i, j, k, ta, tb, tc) in polys:
        L.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (i, j, k, ta[0], ta[1], tb[0], tb[1], tc[0], tc[1]))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(L) + "\n")
    return len(pts), len(polys)


def main():
    pieces = build_pieces()
    sd = os.path.join(OUT, "structs"); os.makedirs(sd, exist_ok=True)
    stats = []
    for M, nm in zip(pieces, NAMES):
        stats.append((nm,) + write_pie(M, os.path.join(sd, nm)))
    postm = gatepost_mesh(); gates = build_gate_pieces()
    stats.append((POSTNAME,) + write_pie(postm, os.path.join(sd, POSTNAME)))
    # Truemmer des Torpfeilers (Sprite g65 36): Block eingestuerzt, Stummel steht noch, Schutt
    import mdlib
    def nzf(x, z): return 0.10 * (math.sin(6.1 * x + 1.3) + math.sin(5.3 * z + 0.4)) * 0.6
    postr = mdlib.double_sided(mdlib.clip_below(postm, 0.30, 0.18, 0.05, nzf))
    mdlib.mound(postr, uv, "soot", 0.5, 0.6, 0.22, 177); mdlib.rubble(postr, uv, ["block", "block", "soot", "stripe"], 0.6, 0.7, 14, 178)
    stats.append((POSTRUIN,) + write_pie(postr, os.path.join(sd, POSTRUIN)))
    for M, nm in zip(gates, GATENAMES):
        stats.append((nm,) + write_pie(M, os.path.join(sd, nm)))
    for f in os.listdir(sd):                                   # Reste frueherer Fassungen (16 Stuecke) weg
        if re.match(r"mdwall\d\d\.pie$", f): os.remove(os.path.join(sd, f))
    tp = os.path.join(OUT, "texpages"); os.makedirs(tp, exist_ok=True)
    tex = make_texture(); tex.save(os.path.join(tp, PAGE), optimize=True)
    old = os.path.join(tp, PAGE[:-4] + ".ktx2")
    if os.path.exists(old): os.remove(old)                     # ktx2pack.py wandelt die neue Seite wieder um
    msg = ", ".join("%s %d Pkt/%d Dr" % s for s in stats)
    sj = os.path.join(OUT, "stats", "structure.json")
    if os.path.exists(sj):
        S = json.load(open(sj, encoding="utf-8"))
        base = dict(S.get("A0HardcreteMk1Wall", {}))
        if base:
            base["id"] = SID; base["name"] = "Concrete Rampart"; base["structureModel"] = list(NAMES)
            base.pop("baseModel", None)
            S[SID] = base
        gbase = dict(S.get("A0HardcreteMk1Gate", {}))
        if gbase:                                               # (28.11.) Tor und Torpfeiler zum Mayday-Mauersatz
            g = dict(gbase); g["id"] = GID; g["name"] = "Concrete Rampart Gate"; g["structureModel"] = list(GATENAMES); g.pop("baseModel", None)
            S[GID] = g
            q = dict(base or gbase); q["id"] = PID; q["name"] = "Concrete Gate Post"; q["type"] = "WALL"; q["wallPost"] = True
            q["structureModel"] = [POSTNAME]; q["hitpoints"] = gbase.get("hitpoints", 700); q["buildPoints"] = gbase.get("buildPoints", 250)
            q["buildPower"] = gbase.get("buildPower", 50); q.pop("baseModel", None)
            S[PID] = q
        # (29.11. 00:22 "Wenn man Stacheldraht oder etwas anderes direkt vor den Mauern platziert, sollte sich da nicht das Stueckmodell
        # veraendern"): Mauer-Familien (Engine structure.cpp wallFamiliesJoin) - der Mayday-Satz verbindet sich nur mit sich selbst,
        # Hindernisse (Stacheldraht, Panzersperren, Igel, Kiste) verbinden sich mit keiner Mauer mehr; die uebrigen Mauern wie bisher
        FAM = {SID: "mayday", GID: "mayday", PID: "mayday", "A0BarbedWire": "wire", "A0TankTrap": "traps", "A0TankTrapHeavy": "traps",
               "A0BaBaHedgehog": "hedgehog", "A0MaydayCrate": "crate", "A0MaydaySandbags": "maydaysand",
               # (29.11. #2) "oder etwas anderes": alle uebrigen Mauer-artigen Hindernisse bekommen ebenfalls eigene Familien; echte Mauern
               # (Scav, Wehrgang, Hardcrete, Kollektiv, NEXUS, ihre Tore) bleiben untereinander verbunden ("wall")
               "A0BaBaHorizontalWall": "wall", "A0BaBaGate": "wall", "A0BaBaWallWalk": "wall", "A0HardcreteMk1Wall": "wall",
               "A0HardcreteMk1Gate": "wall", "CollectiveWall": "wall", "NEXUSWall": "wall",
               "A0BaBaContainerB": "container", "A0BaBaContainerG": "container", "A0BaBaContainerR": "container", "A0BaBaContainerY": "container",
               "A0BaBaPipeline": "pipe", "A0BaBaPipelineBroken": "pipe", "A0BaBaSandbagWall": "sandbag", "A0HescoWall": "hesco",
               "A0BaBaTrench": "trench", "A0BaBaTrenchCover": "trench", "A0BaBaTrenchDeep": "trench", "A0BaBaTrenchDeepCover": "trench",
               "A0BaBaTrenchEarth": "trench", "A0BaBaTrenchEarthDeep": "trench", "TankTrapC": "traps"}
        for k, v in S.items():   # Eck-/Kartenstuecke der echten Mauern (A0BaBaWall*, A0BabaCornerWall, *CWall) gehoeren zu "wall"
            if isinstance(v, dict) and v.get("type") == "CORNER WALL" and k not in FAM and k != "LookOutTower":
                FAM[k] = "wall"
        for k, fam in FAM.items():
            if k in S: S[k]["wallFamily"] = fam
        json.dump(S, open(sj, "w", encoding="utf-8"), indent=4, sort_keys=True)
        fj = os.path.join(OUT, "stats", "features.json")
        if os.path.exists(fj):
            import mdlib
            F = json.load(open(fj, encoding="utf-8")); mdlib.ruin_feature(F, PID, POSTRUIN, 1, 1)
            json.dump(F, open(fj, "w", encoding="utf-8"), indent=4, sort_keys=True)
        rj = os.path.join(OUT, "stats", "research.json"); nres = 0
        PAIRS = [("A0HardcreteMk1Wall", SID), ("A0HardcreteMk1Gate", GID), ("A0HardcreteMk1Gate", PID)]
        if os.path.exists(rj):
            R = json.load(open(rj, encoding="utf-8"))
            for r in R.values():
                rs = r.get("resultStructures")
                for src, dst in PAIRS:
                    if isinstance(rs, list) and src in rs and dst not in rs: rs.append(dst); nres += 1
            json.dump(R, open(rj, "w", encoding="utf-8"), indent=4, sort_keys=True)
        nscr = 0
        for root, _d, files in os.walk(os.path.join(OUT, "script")):
            for f in files:
                if not f.endswith(".js"): continue
                p = os.path.join(root, f); s = open(p, encoding="utf-8", errors="replace").read(); t = s
                for src, dst in PAIRS:
                    if '"%s"' % dst in t: continue
                    t = re.sub(r'enableStructure\("%s",\s*([^)]+)\);' % src, lambda m, dst=dst: '%s enableStructure("%s", %s);' % (m.group(0), dst, m.group(1)), t)
                if t != s: open(p, "w", encoding="utf-8").write(t); nscr += 1
        print("Betonmauer (Mayday-Nachbau): %s, Forschung %d, Skripte %d" % (msg, nres, nscr))
    else:
        print("Betonmauer: %s (ohne Stats)" % msg)
    if PREVIEW: preview(pieces, tex); preview_gate(postm, gates, pieces, tex)


# ---------------------------------------------------------------- Vorschau
def raster(img, zb, tris, proj, tex, shade):
    Hh, Ww = zb.shape
    tx = np.asarray(tex).astype(float); th, tw = tx.shape[:2]
    for (a, b, c), (ta, tb, tc) in tris:
        A_, B_, C_ = proj(a), proj(b), proj(c)
        pa, pb, pc = pie(a), pie(b), pie(c)
        n = np.cross(np.subtract(pb, pa), np.subtract(pc, pa)); nl = np.linalg.norm(n)
        if nl < 1e-12: continue
        n = n / nl
        sh = shade(n)
        if sh is None: continue                                 # Rueckseite
        xs = [A_[0], B_[0], C_[0]]; ys = [A_[1], B_[1], C_[1]]
        x0, x1 = int(max(0, math.floor(min(xs)))), int(min(Ww - 1, math.ceil(max(xs))))
        y0, y1 = int(max(0, math.floor(min(ys)))), int(min(Hh - 1, math.ceil(max(ys))))
        if x1 < x0 or y1 < y0: continue
        den = (B_[1] - C_[1]) * (A_[0] - C_[0]) + (C_[0] - B_[0]) * (A_[1] - C_[1])
        if abs(den) < 1e-12: continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((B_[1] - C_[1]) * (gx - C_[0]) + (C_[0] - B_[0]) * (gy - C_[1])) / den
        w1 = ((C_[1] - A_[1]) * (gx - C_[0]) + (A_[0] - C_[0]) * (gy - C_[1])) / den
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
        if not m.any(): continue
        z = w0 * A_[2] + w1 * B_[2] + w2 * C_[2]
        u = w0 * ta[0] + w1 * tb[0] + w2 * tc[0]; v = w0 * ta[1] + w1 * tb[1] + w2 * tc[1]
        col = tx[np.clip((v * th).astype(int), 0, th - 1), np.clip((u * tw).astype(int), 0, tw - 1)] * sh
        sub = zb[y0:y1 + 1, x0:x1 + 1]; ok = m & (z > sub)
        sub[ok] = z[ok]; img[y0:y1 + 1, x0:x1 + 1][ok] = col[ok]


def rotate(tris, quarter, off=(0.0, 0.0)):
    out = []
    for (a, b, c), t in tris:
        def tr(v):
            x, z, h = v
            for _ in range(quarter): x, z = -z, x                 # gegen den Uhrzeigersinn (von oben, Norden oben)
            return (x + off[0], z + off[1], h)
        out.append(((tr(a), tr(b), tr(c)), t))
    return out


# Mayday-Projektion, abgemessen: Kachelmitte (32.1, 44.1), X (32,16), Y (-32,16), Hoehe 39.2 px; Licht von links oben (Plan x, z, h)
MD = dict(cx=32.1, cy=44.1, Hz=39.2)     # (Mayday-Enden sind schraeg abgeschraegt - im WZ-Satz senkrecht, sonst klaffen die Fugen)
MD_LIGHT = np.array([-0.40, -0.70, 0.60])


def mayday(tris, tex, quarter=0, S=8):
    img = np.zeros((64 * S, 64 * S, 3)); img[:] = (70, 80, 100); zb = np.full((64 * S, 64 * S), -1e9)
    L = MD_LIGHT / np.linalg.norm(MD_LIGHT); Lp = np.array(pie(L))
    view = np.array(pie((0.612, -0.612, 0.5)))                # Blick von +X +Y oben (Plan: x, -z)
    def shade(n):
        if float(np.dot(n, view)) < -1e-6: return None
        return 0.24 + 0.76 * max(0.0, float(np.dot(n, Lp)))
    def proj(v):
        x, z, h = v; X, Y = x, -z
        return ((MD["cx"] + 32 * X - 32 * Y) * S, (MD["cy"] + 16 * X + 16 * Y - MD["Hz"] * h) * S, X + Y + 0.816 * h)
    raster(img, zb, rotate(tris, quarter), proj, tex, shade)
    return Image.fromarray(img.clip(0, 255).astype(np.uint8))


def sprite(i, S=8):
    import zipfile, io
    z = zipfile.ZipFile("/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad/mayart/out/Einzelbilder.zip")
    names = sorted(n for n in z.namelist() if n.startswith("g65_"))
    im = Image.open(io.BytesIO(z.read(names[i]))).convert("RGBA")
    big = Image.new("RGBA", (64 * S, 64 * S), (70, 80, 100, 255)); big.alpha_composite(im.resize((64 * S, 64 * S), Image.NEAREST))
    return big.convert("RGB")


def wz_view(tris, tex, yaw=20, pitch=45, size=420, scale=300, cyf=0.6):
    """Blick wie die Spielkamera (von Sueden schraeg oben), WZ-aehnliches Licht"""
    img = np.zeros((size, size, 3)); img[:] = (58, 64, 82); zb = np.full((size, size), -1e9)
    cy_, sy_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    L = np.array(pie((-0.45, -0.55, 0.70))); L /= np.linalg.norm(L)
    view = np.array(pie((-cp * sy_, -cp * cy_, sp)))           # zur Kamera (Rueckseiten weg wie im Spiel)
    def shade(n):
        if float(np.dot(n, view)) < -1e-6: return None
        return 0.35 + 0.65 * max(0.0, float(np.dot(n, L)))
    def proj(v):
        x, z, h = v
        X = x * cy_ - z * sy_; Zd = x * sy_ + z * cy_
        Y = h * cp + Zd * sp; Dp = h * sp - Zd * cp
        return (size / 2 + X * scale, size * cyf - Y * scale, Dp)
    raster(img, zb, tris, proj, tex, shade)
    return Image.fromarray(img.clip(0, 255).astype(np.uint8))


def preview(pieces, tex):
    from PIL import ImageDraw
    os.makedirs(PREVIEW, exist_ok=True)
    H_, X_, T_, L_ = [p.tris for p in pieces]
    # 1) alle sechs Mayday-Sprites gegen das Modell in derselben Ansicht
    cases = [(196, H_, 0, "196 gerade X"), (197, H_, 1, "197 gerade Y"), (198, L_, 0, "198 Ecke"), (199, L_, 3, "199 Ecke"),
             (200, L_, 2, "200 Ecke"), (201, L_, 1, "201 Ecke")]
    S = 8; W = Image.new("RGB", (6 * (64 * S + 8), 2 * (64 * S + 8) + 24), (25, 25, 32)); d = ImageDraw.Draw(W)
    for k, (i, tr, q, nm) in enumerate(cases):
        W.paste(sprite(i, S), (k * (64 * S + 8), 24)); W.paste(mayday(tr, tex, q, S), (k * (64 * S + 8), 24 + 64 * S + 8))
        d.text((k * (64 * S + 8) + 6, 6), nm, fill=(255, 230, 120))
    W.save(os.path.join(PREVIEW, "mdwall_vergleich.png"))
    W1 = Image.new("RGB", (6 * 72, 2 * 72), (25, 25, 32))     # 1:1-Groesse, 3-fach ohne Glaettung
    for k, (i, tr, q, nm) in enumerate(cases):
        W1.paste(sprite(i, 1), (k * 72, 0)); W1.paste(mayday(tr, tex, q, 1), (k * 72, 72))
    W1.resize((W1.width * 3, W1.height * 3), Image.NEAREST).save(os.path.join(PREVIEW, "mdwall_vergleich_1zu1.png"))
    # 2) die vier WZ-Stuecke
    W2 = Image.new("RGB", (4 * 420, 2 * 420), (30, 30, 40)); d2 = ImageDraw.Draw(W2)
    for k, (tr, nm) in enumerate(((H_, "gerade"), (X_, "Kreuz"), (T_, "T-Stueck"), (L_, "Ecke"))):
        W2.paste(wz_view(tr, tex, 25, 42), (k * 420, 0)); W2.paste(wz_view(tr, tex, 205, 42), (k * 420, 420))
        d2.text((k * 420 + 8, 6), nm + " (von Sueden)", fill=(255, 230, 120)); d2.text((k * 420 + 8, 426), nm + " (von Norden)", fill=(255, 230, 120))
    W2.save(os.path.join(PREVIEW, "mdwall_stuecke.png"))
    # 3) Anlage wie im Spiel (Modellwahl und Drehung wie structure.cpp wallType/wallDir)
    types = [0, 0, 0, 0, 0, 3, 3, 2, 0, 3, 3, 2, 0, 2, 2, 1]
    dirs = [0, 0, 2, 0, 3, 0, 3, 0, 1, 1, 2, 2, 3, 1, 3, 0]   # Viertel gegen den Uhrzeigersinn
    tiles = []
    def line(a, b):
        (x0, y0), (x1, y1) = a, b; n = max(abs(x1 - x0), abs(y1 - y0))
        return [(x0 + (x1 - x0) * k // n, y0 + (y1 - y0) * k // n) for k in range(n + 1)]
    for a, b in (((1, 1), (8, 1)), ((8, 1), (8, 5)), ((8, 5), (6, 5)), ((6, 5), (6, 7)), ((6, 7), (1, 7)), ((1, 7), (1, 1)),
                 ((4, 1), (4, 7)), ((1, 3), (8, 3)), ((-1, 5), (1, 5)), ((10, 2), (10, 7)), ((10, 7), (12, 7))):
        for t in line(a, b):
            if t not in tiles: tiles.append(t)
    Tset = set(tiles); lay = []; models = [H_, X_, T_, L_]
    for (tx_, ty_) in tiles:
        o = (1 if (tx_ - 1, ty_) in Tset else 0) | (2 if (tx_ + 1, ty_) in Tset else 0) | (4 if (tx_, ty_ - 1) in Tset else 0) | (8 if (tx_, ty_ + 1) in Tset else 0)
        lay += rotate(models[types[o]], dirs[o], (tx_ - 5.5, -ty_ + 4.0))
    wz_view(lay, tex, 15, 50, size=1300, scale=92, cyf=0.5).save(os.path.join(PREVIEW, "mdwall_anlage.png"))
    Z = Image.new("RGB", (2 * 640, 2 * 640), (30, 30, 40)); dz = ImageDraw.Draw(Z)
    for k, (cx, cz, nm) in enumerate(((4.0, -2.2, "T oben + Kreuz"), (6.6, -5.6, "Einbuchtung"), (0.3, -5.0, "Ausleger (T)"), (10.6, -6.4, "Ecke + Ende"))):
        sub = rotate(lay, 0, (-(cx - 5.5), -(cz + 4.0)))
        Z.paste(wz_view(sub, tex, 15, 45, size=640, scale=190, cyf=0.55), ((k % 2) * 640, (k // 2) * 640))
        dz.text(((k % 2) * 640 + 8, (k // 2) * 640 + 6), nm, fill=(255, 230, 120))
    Z.save(os.path.join(PREVIEW, "mdwall_nah.png"))
    print("Vorschau:", PREVIEW)


def preview_gate(postm, gates, pieces, tex):
    """(28.11.) Torpfeiler gegen die vier Sprites; Anlage Mauer - Pfeiler - Tor - Pfeiler - Mauer, Tor zu und offen"""
    from PIL import ImageDraw
    H_ = pieces[0].tris
    def shift(tris, dx, dz=0.0, dh=0.0):
        return [(tuple((v[0] + dx, v[1] + dz, v[2] + dh) for v in tr), t) for tr, t in tris]
    S = 8; W = Image.new("RGB", (4 * (64 * S + 8), 2 * (64 * S + 8) + 24), (25, 25, 32)); d = ImageDraw.Draw(W)
    ctx = postm.tris + shift(H_, -1.0)                           # mit dem Mauerstueck daneben (die Sprites zeigen den Stummel)
    for k, (i, q) in enumerate(((205, 0), (202, 1), (204, 2), (203, 3))):
        W.paste(sprite(i, S), (k * (64 * S + 8), 24)); W.paste(mayday(ctx, tex, q, S), (k * (64 * S + 8), 24 + 64 * S + 8))
        d.text((k * (64 * S + 8) + 6, 6), "Sprite %d / Modell" % i, fill=(255, 230, 120))
    W.save(os.path.join(PREVIEW, "mdgate_vergleich.png"))
    W1 = Image.new("RGB", (4 * 72, 2 * 72), (25, 25, 32))
    for k, (i, q) in enumerate(((205, 0), (202, 1), (204, 2), (203, 3))):
        W1.paste(sprite(i, 1), (k * 72, 0)); W1.paste(mayday(ctx, tex, q, 1), (k * 72, 72))
    W1.resize((W1.width * 3, W1.height * 3), Image.NEAREST).save(os.path.join(PREVIEW, "mdgate_vergleich_1zu1.png"))
    # Anlage: Mauer x=-4..-2, Pfeiler -1 (Stummel nach Westen), Tor 0 und 1, Pfeiler 2 (gedreht, Stummel nach Osten), Mauer 3..5
    G = gates[0].tris
    def scene(open_):
        sink = -(GH - 1.0 / 128) if open_ else 0.0
        lay = []
        for x in (-4, -3, -2): lay += shift(H_, x)
        lay += shift(postm.tris, -1)
        lay += shift(G, 0, 0, sink) + shift(G, 1, 0, sink)
        lay += shift(rotate(postm.tris, 2), 2)
        for x in (3, 4, 5): lay += shift(H_, x)
        gm = Mesh(); gnd = uv("floor", 0.5, 0.5)
        for gx in range(-5, 7):                                  # Boden (nur Vorschau) - verdeckt das versenkte Tor
            for gz in (-2, -1, 0, 1):
                gm.quad((gx - 0.5, gz, -0.002), (gx + 0.5, gz, -0.002), (gx + 0.5, gz + 1, -0.002), (gx - 0.5, gz + 1, -0.002), gnd, gnd, gnd, gnd, out=(0, 0, 1))
        return lay + gm.tris
    Z = Image.new("RGB", (2 * 900, 2 * 560), (30, 30, 40)); dz = ImageDraw.Draw(Z)
    for k, (op, yaw, nm) in enumerate(((False, 20, "Tor zu (von Sueden)"), (True, 20, "Tor offen - Oberkante = Schiene (von Sueden)"),
                                         (False, 200, "Tor zu (von Norden)"), (True, 200, "Tor offen (von Norden)"))):
        sub = rotate(scene(op), 0, (-0.5, 0.0))
        Z.paste(wz_view(sub, tex, yaw + 25, 40, size=900, scale=175, cyf=0.58).crop((0, 170, 900, 730)), ((k % 2) * 900, (k // 2) * 560))
        dz.text(((k % 2) * 900 + 8, (k // 2) * 560 + 6), nm, fill=(255, 230, 120))
    Z.save(os.path.join(PREVIEW, "mdgate_anlage.png"))
    # Einzelteile
    W2 = Image.new("RGB", (3 * 420, 420), (30, 30, 40)); d2 = ImageDraw.Draw(W2)
    for k, (tr, yaw, nm) in enumerate(((postm.tris, 30, "Torpfeiler (Tuerseite rechts)"), (postm.tris, 210, "Torpfeiler (Mauerseite)"),
                                        (gates[3].tris, 30, "Tor-Ecke"))):
        W2.paste(wz_view(tr, tex, yaw, 38, scale=260), (k * 420, 0)); d2.text((k * 420 + 8, 6), nm, fill=(255, 230, 120))
    W2.save(os.path.join(PREVIEW, "mdgate_teile.png"))


if __name__ == "__main__":
    main()
