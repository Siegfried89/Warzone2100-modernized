"""mdprops.py OUT [--preview DIR] - (Wunsch 28.11. 21:49) kleine Mayday-Nachbauten, Vorlage die Mayday-Sprites (nur zum Abmessen, nichts
davon im Paket), gleiche Projektion wie die Betonmauer (mdwall.py), eine gemeinsame Texturseite page-1432-mdprops.png:
 - Sandsaecke (g65 220 gerade X, 225 gerade Y, 222/224/221/223 die vier Ecken) als WZ-Mauersatz: gerade, Kreuz, T, Ecke.
   (29.11.) Groesse und Farbe wie die Scav-Sandsackmauer: einreihig, drei Lagen einzelner Saecke im Verband (7/6/8 je Kachel), unten
   0.19 breit, oben 0.13, 0.16 hoch, braungelb; jeder Sack leicht verschieden. Bauwerk A0MaydaySandbags (Werte der Scav-Sandsackmauer)."""
import sys, os, json, math, re
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mdlib as L

OUT = sys.argv[1]
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
PAGE = "page-1432-mdprops.png"
AT = L.Atlas(1024, 1024, {
    "bag0": (0, 0, 128, 128), "bag1": (128, 0, 128, 128), "bag2": (256, 0, 128, 128), "bag3": (384, 0, 128, 128),
    "bag4": (512, 0, 128, 128), "bag5": (640, 0, 128, 128),
    # Zelte (weiss, braun, gruen): Plane, Stirnwand mit Rahmen und Tuer, Rahmen-Band, Luefter
    "t0body": (0, 128, 256, 256), "t1body": (256, 128, 256, 256), "t2body": (512, 128, 256, 256),
    "t0end": (0, 384, 256, 128), "t1end": (256, 384, 256, 128), "t2end": (512, 384, 256, 128),
    "t0rim": (768, 128, 128, 64), "t1rim": (768, 192, 128, 64), "t2rim": (768, 256, 128, 64),
    "vent": (896, 128, 64, 64),
    # Container (quadratisch, grau): Seiten mit Rahmen und Feldern, Deckel
    "cside": (0, 512, 256, 256), "ctop": (256, 512, 256, 256),
    # Solarpaneel (g65 209): blaue Zellen, weisses Blech, graues Blech, schwarz
    "spcell": (512, 512, 128, 512), "spwhite": (640, 512, 128, 128), "spgrey": (640, 640, 128, 128), "spblack": (640, 768, 64, 64),
    "spback": (768, 512, 128, 256),
})
uv = AT.uv

# ---------------------------------------------------------------- Sandsaecke
SB_NAMES = ["mdsandh.pie", "mdsandx.pie", "mdsandt.pie", "mdsandl.pie"]
SB_ID = "A0MaydaySandbags"
SB_A, SB_B, SB_H = 0.154, 0.106, 0.155      # Umriss-Vergleich mit Sprite 220/225 (Hoehe etwas mehr: die Kissenform verliert oben)
NB = 7                                       # Saecke je Kachel und Reihe
BL = 1.0 / NB


def bag(M, cx, cz, h0, ln, wd, ht, ang, mat):
    """ein Sack: Kissenform (unten eingezogen, Mitte breit, oben gerundet), lange Seite entlang ang"""
    ca, sa = math.cos(ang), math.sin(ang)
    def P(u, v, h):                          # u laengs, v quer (in halben Massen)
        x, z = u * ln / 2, v * wd / 2
        return (cx + x * ca - z * sa, cz + x * sa + z * ca, h0 + h * ht)
    rings = [(0.88, 0.0), (1.0, 0.40), (0.86, 0.82)]      # (Faktor, Hoehe)
    top = (0.55, 1.0)
    def ring(f, hh):
        return [P(-f, -f, hh), P(f, -f, hh), P(f, f, hh), P(-f, f, hh)]
    R = [ring(f, hh) for f, hh in rings] + [ring(*top)]
    c0 = P(0, 0, 0.5)
    for k in range(len(R) - 1):
        for j in range(4):
            a, b, c, d = R[k][j], R[k][(j + 1) % 4], R[k + 1][(j + 1) % 4], R[k + 1][j]
            mid = np.mean([a, b, c, d], 0)
            vv0, vv1 = 0.55 + 0.45 * (1 - rings[k][1]), 0.55 + 0.45 * (1 - (rings[k + 1][1] if k + 1 < len(rings) else 1.0))
            M.quad(a, b, c, d, uv(mat, j / 4, vv0), uv(mat, (j + 1) / 4, vv0), uv(mat, (j + 1) / 4, vv1), uv(mat, j / 4, vv1),
                   out=tuple(np.subtract(mid, c0)))
    t = R[-1]
    M.quad(*t, uv(mat, 0.1, 0.1), uv(mat, 0.9, 0.1), uv(mat, 0.9, 0.5), uv(mat, 0.1, 0.5), out=(0, 0, 1))


# (29.11. 00:22 "die neuen Sandsaecke sind noch viel zu hell und zu gross. An die bereits bestehenden angleichen. Farblich eher ins
# Braungelbe"): wie die Scav-Sandsackmauer (sandbag.py): einreihig, drei Lagen, unten 0.19 breit, oben 0.13, 0.16 hoch, Sack ~0.14 lang
SB_LAYERS = [(7, 0.190, 0.000, 0.062), (6, 0.160, 0.050, 0.060), (8, 0.130, 0.100, 0.060)]   # (Saecke je Kachel, Breite, Unterkante, Hoehe)


def bag_row(M, x0, x1, axis, rng_key):
    """Saecke entlang einer Achse (axis 'x' oder 'z') von x0 bis x1 (Kachelkoordinaten): drei Lagen im Verband, je ein Sack quer"""
    for layer, (nb, wd, h0, ht) in enumerate(SB_LAYERS):
        bl = 1.0 / nb                                         # 7 / 6 / 8 je Kachel: Fugen versetzt, kein Sack ueber der Kachelgrenze
        k0 = int(math.floor(x0 / bl)) - 1; k1 = int(math.ceil(x1 / bl)) + 1
        for k in range(k0, k1 + 1):
            c = (k + 0.5) * bl
            if c < x0 - bl * 0.4 or c > x1 + bl * 0.4: continue
            key = ((k % nb) * 7 + layer * 3 + rng_key) % 97
            r = np.random.RandomState(1000 + key)
            ln = bl * r.uniform(1.00, 1.08); w2 = wd * r.uniform(0.94, 1.05); h2 = ht * r.uniform(0.92, 1.08)
            dc = r.uniform(-0.006, 0.006); dv = r.uniform(-0.006, 0.006); ang = r.uniform(-0.06, 0.06)
            lim = 0.5 - abs(c + dc) - 0.004                      # nicht ueber die Kachelgrenze (offene Enden ohne Schnittkante)
            if lim * 2 < ln: ln = max(lim * 2, bl * 0.8)
            mat = "bag%d" % r.randint(6)
            if axis == "x": bag(M, c + dc, dv, h0, ln, w2, h2, ang, mat)
            else: bag(M, dv, c + dc, h0, ln, w2, h2, math.pi / 2 + ang, mat)


def clip_tile(M, lim=0.5):
    """alle Dreiecke auf die Kachel |x|,|z| <= lim beschneiden (Saecke an der Grenze setzt das Nachbarstueck fort)"""
    out = L.Mesh()
    planes = [(0, 1), (0, -1), (1, 1), (1, -1)]           # (Achse, Vorzeichen): s * v[ax] <= lim
    for tr, tt in M.tris:
        poly = [(np.array(v, float), np.array(t, float)) for v, t in zip(tr, tt)]
        for ax, s in planes:
            if not poly: break
            res = []
            for i in range(len(poly)):
                (pa, ta), (pb, tb) = poly[i], poly[(i + 1) % len(poly)]
                ina, inb = s * pa[ax] <= lim + 1e-9, s * pb[ax] <= lim + 1e-9
                if ina: res.append((pa, ta))
                if ina != inb:
                    f = (lim - s * pa[ax]) / (s * pb[ax] - s * pa[ax])
                    res.append((pa + (pb - pa) * f, ta + (tb - ta) * f))
            poly = res
        for i in range(1, len(poly) - 1):
            out.tris.append(((tuple(poly[0][0]), tuple(poly[i][0]), tuple(poly[i + 1][0])), (tuple(poly[0][1]), tuple(poly[i][1]), tuple(poly[i + 1][1]))))
    return out


def sandbag_piece(arms):
    M = L.Mesh()
    if "W" in arms and "E" in arms:
        bag_row(M, -0.5, 0.5, "x", 0)
    else:
        if "W" in arms: bag_row(M, -0.5, 0.08, "x", 0)
        if "E" in arms: bag_row(M, -0.08, 0.5, "x", 0)
    if "N" in arms and "S" in arms:
        bag_row(M, -0.5, 0.5, "z", 11)
    else:
        if "N" in arms: bag_row(M, 0.0 if ("W" in arms or "E" in arms) else -0.08, 0.5, "z", 11)
        if "S" in arms: bag_row(M, -0.5, 0.0 if ("W" in arms or "E" in arms) else 0.08, "z", 11)
    return clip_tile(M)


def sandbag_pieces():
    return [sandbag_piece("WE"), sandbag_piece("WENS"), sandbag_piece("WEN"), sandbag_piece("WN")]


# ---------------------------------------------------------------- Zelte (g65 226 weiss, 227 braun, 228 gruen)
# Baracken-Zelt: Querschnitt achteckig (senkrechte Waende 0.197, zwei Schraegen bis 0.349, Dach 0.311 breit), 0.814 breit, 0.974 lang
# (Umriss-Vergleich ohne Schlagschatten mit allen drei Sprites, je 0.89-0.90). Eingang an der Stirnseite -z (im Mayday-Bild vorn links) mit
# hellem Rahmen-Band, Tuer als dunkle Flaeche; oben hinten zwei runde Luefter.
TENT = dict(w=0.80, l=0.974, h1=0.22, x2=0.26, h2=0.37, tw=0.29, ht=0.415)   # Umriss ohne Schlagschatten (0.89), Hoehe nach dem 1:1-Bild etwas mehr
TENT_NAMES = ["mdtentw.pie", "mdtentb.pie", "mdtentg.pie"]
TENT_IDS = [("A0MaydayTentW", "Barracks Tent (White)"), ("A0MaydayTentB", "Barracks Tent (Brown)"), ("A0MaydayTentG", "Barracks Tent (Green)")]


def tent_prof(sc=1.0):
    f = 1 + (sc - 1) * 0.6
    w, h1, x2, h2, tw, ht = TENT["w"] * sc, TENT["h1"] * f, TENT["x2"] * sc, TENT["h2"] * f, TENT["tw"] * sc, TENT["ht"] * f
    return [(-w / 2, 0.0), (-w / 2, h1), (-x2, h2), (-tw / 2, ht), (tw / 2, ht), (x2, h2), (w / 2, h1), (w / 2, 0.0)]


def prism_z(M, prof, z0, z1, mat, ulen=1.0):
    """Profil (x, h) entlang z von z0 bis z1; u laeuft am Profil entlang, v entlang z"""
    per = [0.0]
    for i in range(len(prof) - 1): per.append(per[-1] + math.hypot(prof[i + 1][0] - prof[i][0], prof[i + 1][1] - prof[i][1]))
    tot = per[-1]
    for i in range(len(prof) - 1):
        (x0, h0), (x1, h1) = prof[i], prof[i + 1]
        mx, mh = (x0 + x1) / 2, (h0 + h1) / 2
        u0, u1 = per[i] / tot, per[i + 1] / tot
        v0, v1 = (z0 + TENT["l"] / 2) / ulen, (z1 + TENT["l"] / 2) / ulen
        M.quad((x0, z0, h0), (x1, z0, h1), (x1, z1, h1), (x0, z1, h0), uv(mat, u0, v0), uv(mat, u1, v0), uv(mat, u1, v1), uv(mat, u0, v1),
               out=(mx, 0, mh - TENT["ht"] * 0.4))


def end_face(M, prof, zz, s, mat):
    xs = [p[0] for p in prof]; hs = [p[1] for p in prof]
    x0, x1, h1 = min(xs), max(xs), max(hs)
    for a, b, c in L.earclip(prof):
        M.tri(*[(prof[j][0], zz, prof[j][1]) for j in (a, b, c)],
              *[uv(mat, (prof[j][0] - x0) / (x1 - x0), 1.0 - prof[j][1] / h1) for j in (a, b, c)], out=(0, s, 0))


def cyl(M, cx, cz, r, h0, h1, mat, n=8):
    pts = [(cx + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)]
    for k in range(n):
        a, b = pts[k], pts[(k + 1) % n]
        M.quad((*a, h0), (*b, h0), (*b, h1), (*a, h1), uv(mat, k / n, 1), uv(mat, (k + 1) / n, 1), uv(mat, (k + 1) / n, 0), uv(mat, k / n, 0),
               out=((a[0] + b[0]) / 2 - cx, (a[1] + b[1]) / 2 - cz, 0))
    for k in range(1, n - 1):
        M.tri((*pts[0], h1), (*pts[k], h1), (*pts[k + 1], h1), uv(mat, 0.5, 0.5), uv(mat, 0.5, 0.5), uv(mat, 0.5, 0.5), out=(0, 0, 1))


PORCH = 0.13        # der helle Eingangsrahmen steht vorn heraus (Sprite 226: Rahmen-Beine reichen weiter nach vorn als die Plane)
DOOR = (0.21, 0.25)  # Tueroeffnung halbe Breite, Hoehe


def tent_mesh(c):
    M = L.Mesh(); l = TENT["l"]; back = 0.05
    body, end, rimm = "t%dbody" % c, "t%dend" % c, "t%drim" % c
    z0 = -l / 2 + back                                                    # Plane beginnt hinter dem Rahmen
    prism_z(M, tent_prof(), z0, l / 2, body)
    big = tent_prof(1.05); zf = -l / 2 - PORCH + 0.05
    prism_z(M, big, zf, z0 + 0.01, rimm, ulen=0.6)                       # Eingangsrahmen aussen
    dx_, dh = DOOR
    inner = [(-dx_, 0.0), (-dx_, dh), (dx_, dh), (dx_, 0.0)]
    # Stirnring vorn: Rahmen-Umriss mit Tuer-Ausschnitt (Streifen links, oben, rechts)
    xs = [q[0] for q in big]; hs = [q[1] for q in big]; X0, X1, H1 = min(xs), max(xs), max(hs)
    def tf(x, h): return uv(rimm, (x - X0) / (X1 - X0), 1.0 - h / H1)
    ring = [big[0], big[1], big[2], big[3], big[4], big[5], big[6], big[7], (dx_, 0.0), (dx_, dh), (-dx_, dh), (-dx_, 0.0)]
    for a, b, cc in L.earclip(ring):
        M.tri(*[(ring[j][0], zf, ring[j][1]) for j in (a, b, cc)], *[tf(*ring[j]) for j in (a, b, cc)], out=(0, -1, 0))
    # Laibung der Tueroeffnung (innen), Tuer zurueckgesetzt
    zd = -l / 2 + 0.02
    for (xa, ha), (xb, hb) in ((inner[0], inner[1]), (inner[1], inner[2]), (inner[2], inner[3])):
        cx_, ch_ = (xa + xb) / 2, (ha + hb) / 2
        M.quad((xa, zf, ha), (xb, zf, hb), (xb, zd, hb), (xa, zd, ha), uv(rimm, 0.1, 0.2), uv(rimm, 0.9, 0.2), uv(rimm, 0.9, 0.8), uv(rimm, 0.1, 0.8),
               out=(-cx_, 0, dh / 2 - ch_))
    M.quad((-dx_, zd, 0.0), (dx_, zd, 0.0), (dx_, zd, dh), (-dx_, zd, dh), uv(end, 0.26, 1.0), uv(end, 0.74, 1.0), uv(end, 0.74, 0.24),
           uv(end, 0.26, 0.24), out=(0, -1, 0))
    end_face(M, tent_prof(), l / 2, 1, body)                             # hintere Stirnwand
    for vx in (-0.075, 0.075):
        cyl(M, vx, l / 2 - 0.2, 0.034, TENT["ht"] - 0.01, TENT["ht"] + 0.022, "vent")
    return M


# ---------------------------------------------------------------- quadratischer Container (g65 234)
CTR = dict(s=0.64, h=0.60, ch=0.04)    # Sprite 234: senkrechte Kante ~25 px = 0.64 hoch, fast ein Wuerfel
CTR_NAME, CTR_ID = "mdcrate.pie", "A0MaydayCrate"


def crate_mesh():
    M = L.Mesh(); a = CTR["s"] / 2; h = CTR["h"]; ch = CTR["ch"]
    # Quader mit abgeschraegten senkrechten Kanten und Deckelkante
    oct_ = [(-a + ch, -a), (a - ch, -a), (a, -a + ch), (a, a - ch), (a - ch, a), (-a + ch, a), (-a, a - ch), (-a, -a + ch)]
    top = [(x * (a - ch) / a, z * (a - ch) / a) for x, z in oct_]
    for k in range(8):
        p, q = oct_[k], oct_[(k + 1) % 8]
        side = k % 2 == 0
        L_ = math.hypot(q[0] - p[0], q[1] - p[1])
        mat = "cside"
        u0, u1 = (0.0, 1.0) if side else (0.0, 0.08)
        M.quad((*p, 0.0), (*q, 0.0), (*q, h - ch), (*p, h - ch), uv(mat, u0, 1), uv(mat, u1, 1), uv(mat, u1, 0.06), uv(mat, u0, 0.06),
               out=((p[0] + q[0]) / 2, (p[1] + q[1]) / 2, 0))
        tp, tq = top[k], top[(k + 1) % 8]
        M.quad((*p, h - ch), (*q, h - ch), (*tq, h), (*tp, h), uv(mat, u0, 0.06), uv(mat, u1, 0.06), uv(mat, u1, 0.0), uv(mat, u0, 0.0),
               out=((p[0] + q[0]) / 2, (p[1] + q[1]) / 2, 0.7))
    for k in range(1, 7):
        M.tri((*top[0], h), (*top[k], h), (*top[k + 1], h), *[uv("ctop", (q[0] + a) / (2 * a), (q[1] + a) / (2 * a)) for q in (top[0], top[k], top[k + 1])],
              out=(0, 0, 1))
    return M


# ---------------------------------------------------------------- Solarpaneel (g65 209, Solarfeld in Screenshot 9)
# Weiss-grauer Sockel mit zwei schwarzen Antennen, schraeger Gittermast, oben die Paneel-Leiste aus vier blauen Zellen (1.0 lang,
# 0.26 breit, um 27 Grad nach Norden geneigt - im Mayday-Bild steigt sie nach hinten rechts an), daneben ein weisser Geraetekasten
# mit Stabantenne. Bauwerk A0MaydaySolar = Werte des Solarpaneels (A0SolarPanel), 1 x 1 Feld.
SOLAR_NAME, SOLAR_ID = "mdsolar.pie", "A0MaydaySolar"


def boxp(M, x0, x1, z0, z1, h0, h1, mat, top=None, bottom=False):
    c = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    for k in range(4):
        a, b = c[k], c[(k + 1) % 4]
        M.quad((*a, h0), (*b, h0), (*b, h1), (*a, h1), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0),
               out=((a[0] + b[0]) / 2 - (x0 + x1) / 2, (a[1] + b[1]) / 2 - (z0 + z1) / 2, 0))
    tm = top or mat
    M.quad(*[(*q, h1) for q in c], uv(tm, 0, 0), uv(tm, 1, 0), uv(tm, 1, 1), uv(tm, 0, 1), out=(0, 0, 1))
    if bottom: M.quad(*[(*q, h0) for q in c], uv(tm, 0, 0), uv(tm, 1, 0), uv(tm, 1, 1), uv(tm, 0, 1), out=(0, 0, -1))


def beam(M, p, q, r, mat):
    """duenner Vierkant-Stab von p nach q (Plan-Koordinaten), Kantenlaenge 2r"""
    p, q = np.array(p, float), np.array(q, float); d = q - p; d /= np.linalg.norm(d)
    a = np.cross(d, [0, 0, 1.0]);
    if np.linalg.norm(a) < 1e-6: a = np.array([1.0, 0, 0])
    a /= np.linalg.norm(a); b = np.cross(d, a)
    cs = [a * r + b * r, -a * r + b * r, -a * r - b * r, a * r - b * r]
    for k in range(4):
        c0, c1 = cs[k], cs[(k + 1) % 4]
        M.quad(tuple(p + c0), tuple(p + c1), tuple(q + c1), tuple(q + c0), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0), out=tuple((c0 + c1) / 2))


def solar_mesh():
    M = L.Mesh()
    boxp(M, -0.17, 0.17, -0.15, 0.15, 0.0, 0.16, "spwhite", "spgrey")          # Sockel
    boxp(M, -0.10, 0.10, -0.09, 0.09, 0.16, 0.24, "spgrey")                    # Drehkranz
    for ax in (-0.12, -0.07):
        boxp(M, ax - 0.009, ax + 0.009, -0.16, -0.142, 0.05, 0.30, "spblack")  # Antennen vorn
    piv = np.array([0.0, 0.20, 0.90])                                          # Gelenk unter der Paneel-Leiste (Sprite: Leiste ~0.75 ueber dem Sockel)
    for dx in (-0.05, 0.05):                                                   # Gittermast: zwei Holme + Streben
        beam(M, (dx, -0.04, 0.24), (dx * 0.6, piv[1], piv[2] - 0.02), 0.012, "spgrey")
    for t in (0.25, 0.5, 0.75):
        a = np.array([-0.05, -0.04, 0.24]) + t * (np.array([-0.03, piv[1], piv[2] - 0.02]) - np.array([-0.05, -0.04, 0.24]))
        b = np.array([0.05, -0.04, 0.24]) + (t + 0.12) * (np.array([0.03, piv[1], piv[2] - 0.02]) - np.array([0.05, -0.04, 0.24]))
        beam(M, a, b, 0.007, "spgrey")
    # Paneel-Leiste: Ebene durch das Gelenk, 27 Grad geneigt (steigt nach +z), 4 Zellen
    tilt = math.radians(27); ln, wd, th = 1.0, 0.26, 0.022
    dz, dh = math.cos(tilt), math.sin(tilt)
    def P(x, s, n=0.0):                       # x quer, s laengs (-ln/2..ln/2), n senkrecht zur Flaeche
        return (piv[0] + x, piv[1] + s * dz - n * dh, piv[2] + 0.04 + s * dh + n * dz)
    nrm = (0, -dh, dz)
    M.quad(P(-wd / 2, -ln / 2, th), P(wd / 2, -ln / 2, th), P(wd / 2, ln / 2, th), P(-wd / 2, ln / 2, th),
           uv("spcell", 0, 1), uv("spcell", 1, 1), uv("spcell", 1, 0), uv("spcell", 0, 0), out=nrm)
    M.quad(P(-wd / 2, -ln / 2, 0), P(wd / 2, -ln / 2, 0), P(wd / 2, ln / 2, 0), P(-wd / 2, ln / 2, 0),
           uv("spback", 0, 1), uv("spback", 1, 1), uv("spback", 1, 0), uv("spback", 0, 0), out=(0, dh, -dz))
    for (x0, s0, x1, s1) in ((-wd / 2, -ln / 2, wd / 2, -ln / 2), (wd / 2, -ln / 2, wd / 2, ln / 2), (wd / 2, ln / 2, -wd / 2, ln / 2), (-wd / 2, ln / 2, -wd / 2, -ln / 2)):
        mid = P((x0 + x1) / 2, (s0 + s1) / 2, th / 2); cen = P(0, 0, th / 2)
        M.quad(P(x0, s0, 0), P(x1, s1, 0), P(x1, s1, th), P(x0, s0, th), uv("spgrey", 0, 1), uv("spgrey", 1, 1), uv("spgrey", 1, 0), uv("spgrey", 0, 0),
               out=tuple(np.subtract(mid, cen)))
    # Geraetekasten neben der Leiste (+x), unter der Flaeche, mit Stabantenne
    def Q(x, s, n): return P(x, s, n)
    bx0, bx1, s0, s1, n0, n1 = wd / 2 + 0.01, wd / 2 + 0.13, -0.32, 0.22, -0.11, 0.0
    corners = [Q(x, s, n) for x in (bx0, bx1) for s in (s0, s1) for n in (n0, n1)]
    faces = [((0, 1, 3, 2), (-1, 0, 0)), ((4, 6, 7, 5), (1, 0, 0)), ((0, 4, 5, 1), (0, -1, 0)), ((2, 3, 7, 6), (0, 1, 0)), ((1, 5, 7, 3), (0, 0, 1)), ((0, 2, 6, 4), (0, 0, -1))]
    cen = np.mean(corners, 0)
    for (a, b, c, d), _o in faces:
        mid = np.mean([corners[a], corners[b], corners[c], corners[d]], 0)
        M.quad(corners[a], corners[b], corners[c], corners[d], uv("spwhite", 0, 1), uv("spwhite", 1, 1), uv("spwhite", 1, 0), uv("spwhite", 0, 0),
               out=tuple(mid - cen))
    beam(M, Q(bx1 - 0.03, s1 - 0.05, 0.0), np.array(Q(bx1 - 0.03, s1 - 0.05, 0.0)) + np.array([0.0, 0.32, 0.30]), 0.006, "spgrey")
    return M


# ---------------------------------------------------------------- Textur
def make_texture():
    T = np.zeros((AT.h, AT.w, 3), float); T[:] = (120, 110, 90)
    # Sackleinen in sechs Toenen wie im Sprite (gelblich, rosa, sandbraun, oliv), Gewebe, Naht, Schatten unten
    tints = [(128, 98, 50), (118, 88, 44), (136, 106, 56), (112, 84, 40), (126, 98, 54), (106, 78, 38)]   # (29.11. #2) deutlich dunkler, braungelb: zwischen Graben-Sandsaecken (page-431, ~(70,50,24) gerendert) und Scav-Sandsaecken (page-7 Mitte ~(145,110,59))
    for k, base in enumerate(tints):
        h = w = 128
        img = L.surface(h, w, base, 300 + k, mott=0.20, grain=0.20)
        yy, xx = np.mgrid[0:h, 0:w]
        weave = 1.0 + 0.06 * (((xx // 2 + yy // 2) % 2) - 0.5)
        img *= weave[..., None]
        img[:, (xx[0] % 32) < 2] *= 0.82                     # Naehte an den Seiten
        v = (yy + 0.5) / h
        img *= (1.0 - 0.55 * np.clip((v - 0.70) / 0.30, 0, 1) ** 1.2)[..., None]   # unten (Fuge zum Boden/zur unteren Lage) dunkel
        AT.put(T, "bag%d" % k, img)
    # Zelte: Plane (Bahnen laengs, leichte Falten), Rahmen hell, Tuer dunkelgrau; Farben nach Sprite 226/227/228
    looks = [((236, 236, 234), (255, 255, 255), None), ((104, 72, 60), (212, 140, 108), None), ((76, 94, 46), (118, 150, 70), "camo")]
    for c, (body, frame, pat) in enumerate(looks):
        h = w = 256
        img = L.surface(h, w, body, 400 + c, mott=0.16, grain=0.12)
        if pat == "camo":
            n1 = L.pnoise(h, w, 5, 5, 410); n2 = L.pnoise(h, w, 7, 7, 411)
            img[n1 > 0.62] *= np.array([0.62, 0.70, 0.55]); img[(n2 > 0.66) & (n1 <= 0.62)] *= np.array([1.05, 0.88, 0.70])
        yy, xx = np.mgrid[0:h, 0:w]
        img[(yy % 43) < 2] *= 0.82                                # Bahnen (laengs = v)
        img *= (1.0 + 0.05 * np.sin(xx / w * 2 * np.pi * 9 + L.pnoise(h, w, 4, 8, 412) * 6))[..., None]   # Falten
        AT.put(T, "t%dbody" % c, img)
        fr = L.surface(64, 128, frame, 420 + c, mott=0.10, grain=0.10)
        if pat == "camo":
            n = L.pnoise(64, 128, 4, 8, 421); fr[n > 0.6] *= np.array([0.7, 0.75, 0.6])
        AT.put(T, "t%drim" % c, fr)
        e = L.surface(128, 256, frame, 430 + c, mott=0.10, grain=0.10)
        if pat == "camo":
            n = L.pnoise(128, 256, 4, 8, 431); e[n > 0.6] *= np.array([0.7, 0.75, 0.6])
        door = L.surface(128, 256, (112, 110, 106), 440 + c, mott=0.12)
        ey, ex = np.mgrid[0:128, 0:256]
        dm = (ex > 256 * 0.24) & (ex < 256 * 0.76) & (ey > 128 * 0.22)
        e[dm] = door[dm]
        e[dm & (ey < 128 * 0.30)] *= 0.55                         # Schatten unter dem Tuersturz
        AT.put(T, "t%dend" % c, e)
    AT.put(T, "vent", L.surface(64, 64, (150, 150, 152), 450, mott=0.1))
    # Solarpaneel: vier Zellen (dunkelblau mit hellem Raster, graue Rahmen), Rueckseite grau, Blech weiss/grau, schwarz
    h, w = 512, 128
    cell = np.zeros((h, w, 3)); cell[:] = (22, 34, 110)
    cell *= (1.0 + 0.25 * L.pfbm(h, w, 480)[..., None])
    yy, xx = np.mgrid[0:h, 0:w]
    cell[((xx % 21) < 2) | ((yy % 21) < 2)] = (60, 80, 170)               # Zellraster
    cell[((yy % 128) < 8) | ((yy % 128) > 120) | (xx < 6) | (xx > w - 7)] = (150, 150, 150)   # Rahmen je Zelle
    cell[(yy % 128 > 8) & (yy % 128 < 40) & (xx > 8) & (xx < 60)] *= 1.6  # Glanz oben links
    AT.put(T, "spcell", cell)
    AT.put(T, "spback", L.surface(256, 128, (120, 120, 124), 481, mott=0.12))
    AT.put(T, "spwhite", L.surface(128, 128, (236, 236, 232), 482, mott=0.10))
    AT.put(T, "spgrey", L.surface(128, 128, (140, 142, 146), 483, mott=0.14))
    AT.put(T, "spblack", L.surface(64, 64, (16, 16, 18), 484, mott=0.1))
    # Container: graues Blech, Rahmen, erhabene Felder (Licht oben, Schatten unten), Nieten; Deckel mit Luke
    h = w = 256
    cs = L.surface(h, w, (176, 172, 166), 460, mott=0.18, grain=0.16)
    yy, xx = np.mgrid[0:h, 0:w]
    edge = (xx < 10) | (xx > w - 11) | (yy < 8) | (yy > h - 9)
    cs[edge] *= 0.78
    cs[edge] *= 1.0
    cs[(xx < 4) | (yy < 4)] *= 1.45                                # helle Kanten wie im Sprite
    for (x0, x1, y0, y1) in ((28, 120, 30, 120), (136, 228, 30, 120), (28, 228, 140, 226)):
        cs[y0:y1, x0:x1] *= 0.78                                     # vertiefte Felder dunkler
        cs[y0:y0 + 5, x0:x1] *= 0.6; cs[y1 - 5:y1, x0:x1] *= 1.55; cs[y0:y1, x0:x0 + 4] *= 0.7; cs[y0:y1, x1 - 4:x1] *= 1.35
    for x in (18, w - 19):
        for y in range(24, h - 20, 26): cs[y - 2:y + 2, x - 2:x + 2] *= 1.35
    cs *= (1.0 - 0.25 * np.clip((yy / h - 0.8) / 0.2, 0, 1))[..., None]
    AT.put(T, "cside", cs)
    ct = L.surface(h, w, (184, 180, 174), 470, mott=0.16)
    ct[(xx < 10) | (xx > w - 11) | (yy < 10) | (yy > h - 11)] *= 0.8
    hm = (np.abs(xx - 128) < 70) & (np.abs(yy - 128) < 70)
    ct[hm] *= 0.92; ct[(np.abs(np.abs(xx - 128) - 70) < 3) & (np.abs(yy - 128) < 72)] *= 0.55; ct[(np.abs(np.abs(yy - 128) - 70) < 3) & (np.abs(xx - 128) < 72)] *= 0.55
    AT.put(T, "ctop", ct)
    return Image.fromarray(np.clip(T, 0, 255).astype(np.uint8))


# ---------------------------------------------------------------- Stats
def add_stats(S, R, scripts):
    n = 0
    src = S.get("A0BaBaSandbagWall") or S.get("A0HardcreteMk1Wall")
    if src:
        q = dict(src); q["id"] = SB_ID; q["name"] = "Sandbag Line"; q["structureModel"] = list(SB_NAMES); q.pop("baseModel", None)
        q["wallFamily"] = "maydaysand"                        # (29.11.) verbindet sich nur mit sich selbst (Engine wallFamiliesJoin)
        S[SB_ID] = q; n += 1
    pairs = [("A0BaBaSandbagWall" if "A0BaBaSandbagWall" in S else "A0HardcreteMk1Wall", SB_ID)]
    kas = S.get("A0CryoFarm")
    if kas:                                                   # Zelte = Kaserne (bildet Infanterie aus), 1 x 1 Feld
        for (sid, nm), pie_ in zip(TENT_IDS, TENT_NAMES):
            q = dict(kas); q["id"] = sid; q["name"] = nm; q["structureModel"] = [pie_]; q["width"] = 1; q["breadth"] = 1; q.pop("baseModel", None)
            S[sid] = q; n += 1; pairs.append(("A0CryoFarm", sid))
    sol = S.get("A0SolarPanel")
    if sol:                                                   # Solarpaneel: gleiche Werte wie das Solarpaneel der Mod
        q = dict(sol); q["id"] = SOLAR_ID; q["name"] = "Solar Array"; q["structureModel"] = [SOLAR_NAME]; q.pop("baseModel", None)
        S[SOLAR_ID] = q; n += 1; pairs.append(("A0SolarPanel", SOLAR_ID))
    trap = S.get("A0TankTrap")
    if trap:                                                  # Container = Hindernis wie die Panzersperre (verbindet sich mit Mauern)
        q = dict(trap); q["id"] = CTR_ID; q["name"] = "Supply Crate"; q["structureModel"] = [CTR_NAME]; q["hitpoints"] = max(q.get("hitpoints", 150), 300)
        q["wallFamily"] = "crate"
        q.pop("baseModel", None); S[CTR_ID] = q; n += 1; pairs.append(("A0TankTrap", CTR_ID))
    return n, pairs


def main():
    sd = os.path.join(OUT, "structs"); os.makedirs(sd, exist_ok=True)
    sb = sandbag_pieces()
    msg = []
    for M, nm in zip(sb, SB_NAMES):
        msg.append("%s %d/%d" % ((nm,) + L.write_pie(M, os.path.join(sd, nm), PAGE)))
    tents = [tent_mesh(c) for c in range(3)]
    for M, nm in zip(tents, TENT_NAMES):
        msg.append("%s %d/%d" % ((nm,) + L.write_pie(M, os.path.join(sd, nm), PAGE)))
    solar = solar_mesh()
    msg.append("%s %d/%d" % ((SOLAR_NAME,) + L.write_pie(solar, os.path.join(sd, SOLAR_NAME), PAGE)))
    crate = crate_mesh()
    msg.append("%s %d/%d" % ((CTR_NAME,) + L.write_pie(crate, os.path.join(sd, CTR_NAME), PAGE)))
    tp = os.path.join(OUT, "texpages"); os.makedirs(tp, exist_ok=True)
    tex = make_texture(); tex.resize((tex.width // 2, tex.height // 2), Image.LANCZOS).save(os.path.join(tp, PAGE), optimize=True)   # halbe Groesse (Paket < 400 MB)
    old = os.path.join(tp, PAGE[:-4] + ".ktx2")
    if os.path.exists(old): os.remove(old)
    sj = os.path.join(OUT, "stats", "structure.json"); rj = os.path.join(OUT, "stats", "research.json")
    nres = nscr = 0
    if os.path.exists(sj):
        S = json.load(open(sj, encoding="utf-8")); R = json.load(open(rj, encoding="utf-8")) if os.path.exists(rj) else {}
        n, pairs = add_stats(S, R, None)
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
                if '"A0MaydayCrate"' not in t:                              # (28.11.) ab Start wie im Grundspiel (dort in rules.js des Grundspiels)
                    t = re.sub(r'enableStructure\("A0MaydayTentW",\s*([^)]+)\);', lambda m: '%s enableStructure("A0MaydayCrate", %s);' % (m.group(0), m.group(1)), t)
                if t != s: open(p, "w", encoding="utf-8").write(t); nscr += 1
    print("Mayday-Kleinteile: %s; Forschung %d, Skripte %d" % (", ".join(msg), nres, nscr))
    if PREVIEW: preview(sb, tex); preview2(tents, crate, tex, solar)


# ---------------------------------------------------------------- Vorschau
def preview(sb, tex):
    from PIL import ImageDraw
    os.makedirs(PREVIEW, exist_ok=True)
    H_, X_, T_, L_ = [p.tris for p in sb]
    cases = [(220, H_, 0), (225, H_, 1), (222, L_, 0), (224, L_, 3), (221, L_, 2), (223, L_, 1)]
    S = 8; W = Image.new("RGB", (6 * (64 * S + 8), 2 * (64 * S + 8) + 24), (25, 25, 32)); d = ImageDraw.Draw(W)
    for k, (i, tr, q) in enumerate(cases):
        W.paste(L.sprite("g65", i, S), (k * (64 * S + 8), 24))
        W.paste(L.mayday(tr, tex, q, S, cy=44.1 + 3.7), (k * (64 * S + 8), 24 + 64 * S + 8))
        d.text((k * (64 * S + 8) + 6, 6), "Sprite %d / Modell" % i, fill=(255, 230, 120))
    W.save(os.path.join(PREVIEW, "mdsand_vergleich.png"))
    W1 = Image.new("RGB", (6 * 72, 2 * 72), (25, 25, 32))
    for k, (i, tr, q) in enumerate(cases):
        W1.paste(L.sprite("g65", i, 1), (k * 72, 0)); W1.paste(L.mayday(tr, tex, q, 1, cy=44.1 + 3.7), (k * 72, 72))
    W1.resize((W1.width * 3, W1.height * 3), Image.NEAREST).save(os.path.join(PREVIEW, "mdsand_vergleich_1zu1.png"))
    # Anlage
    types = [0, 0, 0, 0, 0, 3, 3, 2, 0, 3, 3, 2, 0, 2, 2, 1]
    dirs = [0, 0, 2, 0, 3, 0, 3, 0, 1, 1, 2, 2, 3, 1, 3, 0]
    tiles = []
    def line(a, b):
        (x0, y0), (x1, y1) = a, b; n = max(abs(x1 - x0), abs(y1 - y0))
        return [(x0 + (x1 - x0) * k // n, y0 + (y1 - y0) * k // n) for k in range(n + 1)]
    for a, b in (((1, 1), (6, 1)), ((6, 1), (6, 5)), ((6, 5), (1, 5)), ((1, 5), (1, 1)), ((3, 1), (3, 5)), ((8, 2), (8, 5))):
        for t in line(a, b):
            if t not in tiles: tiles.append(t)
    Tset = set(tiles); lay = []; models = [H_, X_, T_, L_]
    for (tx_, ty_) in tiles:
        o = (1 if (tx_ - 1, ty_) in Tset else 0) | (2 if (tx_ + 1, ty_) in Tset else 0) | (4 if (tx_, ty_ - 1) in Tset else 0) | (8 if (tx_, ty_ + 1) in Tset else 0)
        lay += L.rotate(models[types[o]], dirs[o], (tx_ - 4.5, -ty_ + 3.0))
    L.wz_view(lay, tex, 15, 48, size=1100, scale=120, cyf=0.5).save(os.path.join(PREVIEW, "mdsand_anlage.png"))
    print("Vorschau:", PREVIEW)


def preview2(tents, crate, tex, solar):
    from PIL import ImageDraw
    cases = [(226, tents[0].tris, 0, 0.0), (227, tents[1].tris, 0, 0.0), (228, tents[2].tris, 0, 0.0), (234, crate.tris, 0, 0.0), (209, solar.tris, 0, 12.0)]
    S = 8; W = Image.new("RGB", (len(cases) * (64 * S + 8), 2 * (64 * S + 8) + 24), (25, 25, 32)); d = ImageDraw.Draw(W)
    for k, (i, tr, q, dy) in enumerate(cases):
        W.paste(L.sprite("g65", i, S), (k * (64 * S + 8), 24)); W.paste(L.mayday(tr, tex, q, S, cy=44.1 + dy), (k * (64 * S + 8), 24 + 64 * S + 8))
        d.text((k * (64 * S + 8) + 6, 6), "Sprite %d / Modell" % i, fill=(255, 230, 120))
    W.save(os.path.join(PREVIEW, "mdzelte_vergleich.png"))
    W1 = Image.new("RGB", (len(cases) * 72, 2 * 72), (25, 25, 32))
    for k, (i, tr, q, dy) in enumerate(cases):
        W1.paste(L.sprite("g65", i, 1), (k * 72, 0)); W1.paste(L.mayday(tr, tex, q, 1, cy=44.1 + dy), (k * 72, 72))
    W1.resize((W1.width * 3, W1.height * 3), Image.NEAREST).save(os.path.join(PREVIEW, "mdzelte_vergleich_1zu1.png"))
    W2 = Image.new("RGB", (5 * 380, 380), (30, 30, 40))
    for k, M in enumerate(tents + [crate, solar]):
        W2.paste(L.wz_view(M.tris, tex, 25, 40, size=380, scale=240, cyf=0.62), (k * 380, 0))
    W2.save(os.path.join(PREVIEW, "mdzelte_wz.png"))


if __name__ == "__main__":
    main()
