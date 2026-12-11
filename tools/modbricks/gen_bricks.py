# gen_bricks.py: Klemmbaustein-Katalog fuer die Hull Forge (Nutzer 06.12. 18:22 "riesiger Klemmbausteinkatalog ohne Noppen, damit einfaches
# Nachbauen ingame moeglich wird - saemtliche Klemmbausteinformen, die es gibt"; 18:28 "es sollen schon die ueblichen Formen sein, keine neuen
# erfinden"). Die klassischen, frei verwendbaren Grundformen (Steine, Platten, Schraegen, Boegen, Rundteile, Keile, Paneele, Rahmen, Balken ...)
# mit den ueblichen Massen, OHNE Noppen, ohne Markennamen, ganz aus eigener Geometrie erzeugt.
# Raster: 1 Noppenabstand = 8 Einheiten, Stein = 9,6 hoch, Platte = 3,2 (Verhaeltnis wie bei allen Klemmbausteinen 5 : 6 : 2).
# Schreibt: data/base/components/bodies/modbrick_*.pie, data/base/modtex/page-2920-modbricks.png (+ _tcmask), und
# data/base/diffs/bricks/stats/body.json (Rumpfe "ModBrick<Gruppe>_<Name>", nicht im Designer, als Teile in der Hull Forge).
# Farbe: die ganze Oberflaeche ist Teamfarben-Flaeche (mittleres Grau) - die Farbfelder der Hull Forge faerben die Steine.
import json
import math
import os

import numpy as np
from PIL import Image
from scipy.spatial import ConvexHull

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
P, H, PL = 8.0, 9.6, 3.2
TEX = "page-2920-modbricks.png"   # (06.12.) eigene Nummer - 900..1805 belegt das lokale Mod-Paket
BODY_DIR = os.path.join(ROOT, "data/base/components/bodies")
SEG = 24   # Kreisteilung fuer runde Teile


# ---------------------------------------------------------------- Textur
def textures():
    S = 256
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    d = np.minimum(np.minimum(xx, S - 1 - xx), np.minimum(yy, S - 1 - yy))
    edge = np.clip(d / 7.0, 0, 1) ** 0.6           # Kante: sanft dunkler (Fuge zwischen den Steinen)
    rng = np.random.default_rng(920)
    noise = rng.normal(0, 1.2, (S, S))
    v = 104 + 24 * edge + noise                       # Mitte 128 = Teamfarbe unveraendert
    img = np.clip(np.stack([v, v, v], axis=2), 0, 255).astype(np.uint8)
    os.makedirs(os.path.join(ROOT, "data/base/modtex"), exist_ok=True)   # eigene Texturseiten (texpages ist das WZ-Untermodul)
    Image.fromarray(img, "RGB").save(os.path.join(ROOT, "data/base/modtex", TEX))
    Image.new("RGBA", (S, S), (255, 255, 255, 255)).save(os.path.join(ROOT, "data/base/modtex", "page-2920_tcmask.png"))   # ganz Teamfarbe
    # (Nutzer 11.12. 03:54 "mit einer Textur mit starkem Spiegeleffekt und Normalmaps, sodass man sie gut sieht. Sie sollen praesent
    # sein"): glaenzender Kunststoff - Glanzkarte hoch (Fugen matter), Normalkarte mit abgerundeten Kanten (die Kanten fangen das Licht)
    bev = 10.0
    dx = np.clip((bev - xx) / bev, 0, 1) - np.clip((xx - (S - 1 - bev)) / bev, 0, 1)    # >0 linker Rand, <0 rechter Rand
    dy = np.clip((bev - yy) / bev, 0, 1) - np.clip((yy - (S - 1 - bev)) / bev, 0, 1)
    nx = -np.sign(dx) * np.abs(dx) ** 1.5 * 0.75 + rng.normal(0, 0.01, (S, S))
    ny = np.sign(dy) * np.abs(dy) ** 1.5 * 0.75 + rng.normal(0, 0.01, (S, S))
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0.05, 1))
    nm = np.stack([(nx * 0.5 + 0.5) * 255, (ny * 0.5 + 0.5) * 255, (nz * 0.5 + 0.5) * 255], axis=2)
    Image.fromarray(np.clip(nm, 0, 255).astype(np.uint8), "RGB").save(os.path.join(ROOT, "data/base/modtex", "page-2920-modbricks_nm.png"))
    spec = 215 - 70 * (1 - edge) + rng.normal(0, 3, (S, S))
    Image.fromarray(np.clip(np.stack([spec, spec, spec], axis=2), 0, 255).astype(np.uint8), "RGB").save(
        os.path.join(ROOT, "data/base/modtex", "page-2920-modbricks_spec.png"))


# ---------------------------------------------------------------- Netz
class Mesh:
    def __init__(self):
        self.P = []
        self.T = []   # (i, j, k, (uv, uv, uv), (n, n, n))

    def vert(self, p):
        self.P.append(tuple(float(round(c, 4)) for c in p))
        return len(self.P) - 1

    def tri(self, a, b, c, uvs, ns):
        self.T.append((self.vert(a), self.vert(b), self.vert(c), uvs, ns))

    def merge(self, other):
        self.T += [(a + len(self.P), b + len(self.P), c + len(self.P), uv, n) for a, b, c, uv, n in other.T]
        self.P += other.P


def unit(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


def plane_axes(n):
    n = np.abs(n)
    if n[1] >= n[0] and n[1] >= n[2]:
        return 0, 2
    if n[0] >= n[2]:
        return 2, 1
    return 0, 1


def flat_face(m, pts, normal):
    """ebene, konvexe Flaeche (Punkte in beliebiger Reihenfolge); UV = Rechteck der Flaeche -> dunkle Fuge am Rand"""
    pts = [np.asarray(p, float) for p in pts]
    n = unit(normal)
    c = sum(pts) / len(pts)
    a0 = unit(pts[0] - c)
    a1 = np.cross(n, a0)
    pts.sort(key=lambda p: math.atan2(np.dot(p - c, a1), np.dot(p - c, a0)))
    i, j = plane_axes(n)
    us = [p[i] for p in pts]
    vs = [p[j] for p in pts]
    u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
    def uv(p):
        return ((p[i] - u0) / max(u1 - u0, 1e-6), (p[j] - v0) / max(v1 - v0, 1e-6))
    for k in range(1, len(pts) - 1):
        a, b, cc = pts[0], pts[k], pts[k + 1]
        if np.dot(np.cross(b - a, cc - a), n) < 0:
            b, cc = cc, b
        m.tri(a, b, cc, (uv(a), uv(b), uv(cc)), (tuple(n),) * 3)


def hull(points):
    """konvexer Koerper aus Eckpunkten (Flaechen eben, Normalen flach)"""
    m = Mesh()
    pts = np.asarray(points, float)
    hl = ConvexHull(pts)
    groups = {}
    for simplex, eq in zip(hl.simplices, hl.equations):
        key = tuple(np.round(eq, 4))
        groups.setdefault(key, set()).update(int(s) for s in simplex)
    for key, idx in groups.items():
        flat_face(m, [pts[i] for i in idx], key[:3])
    return m


def box(x0, x1, y0, y1, z0, z1):
    return hull([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)])


def union(*meshes):
    m = Mesh()
    for o in meshes:
        m.merge(o)
    return m


def extrude_profile(prof, x0, x1):
    """konvexes Profil (z, y) entlang x"""
    return hull([(x, y, z) for (z, y) in prof for x in (x0, x1)])


def revolve(prof, a0=0.0, a1=2 * math.pi, seg=SEG, cx=0.0, cz=0.0, caps=True, ends=True):
    """Drehkoerper: prof = [(r, y), ...] von unten nach oben (Aussenkontur); glatte Normalen an der Seite"""
    m = Mesh()
    full = abs(a1 - a0 - 2 * math.pi) < 1e-6
    n = max(3, int(round(seg * (a1 - a0) / (2 * math.pi))))
    angs = [a0 + (a1 - a0) * k / n for k in range(n + 1)]
    L = len(prof)
    # Profil-Normalen (in r-y-Ebene)
    pn = []
    for k in range(L):
        r0, y0 = prof[max(0, k - 1)]
        r1, y1 = prof[min(L - 1, k + 1)]
        t = unit((r1 - r0, y1 - y0))
        pn.append((t[1], -t[0]))
    total = sum(math.hypot(prof[k + 1][0] - prof[k][0], prof[k + 1][1] - prof[k][1]) for k in range(L - 1)) or 1.0
    acc = [0.0]
    for k in range(L - 1):
        acc.append(acc[-1] + math.hypot(prof[k + 1][0] - prof[k][0], prof[k + 1][1] - prof[k][1]))
    def P3(r, y, a):
        return (cx + r * math.cos(a), y, cz + r * math.sin(a))
    def N3(nr, ny, a):
        return tuple(unit((nr * math.cos(a), ny, nr * math.sin(a))))
    for s in range(n):
        for k in range(L - 1):
            (ra, ya), (rb, yb) = prof[k], prof[k + 1]
            if abs(ra) < 1e-6 and abs(rb) < 1e-6:
                continue
            sharp = abs(pn[k][0] - pn[k + 1][0]) + abs(pn[k][1] - pn[k + 1][1]) > 0.9   # Knick: flache Normale
            na = pn[k] if not sharp else unit((yb - ya, -(rb - ra)))
            nb = pn[k + 1] if not sharp else na
            u0, u1 = 0.25 + 0.5 * s / n, 0.25 + 0.5 * (s + 1) / n
            v0, v1 = acc[k] / total, acc[k + 1] / total
            A, B = P3(ra, ya, angs[s]), P3(ra, ya, angs[s + 1])
            C, D = P3(rb, yb, angs[s + 1]), P3(rb, yb, angs[s])
            nA, nB = N3(na[0], na[1], angs[s]), N3(na[0], na[1], angs[s + 1])
            nC, nD = N3(nb[0], nb[1], angs[s + 1]), N3(nb[0], nb[1], angs[s])
            # Aussenseite: Normale nach aussen -> Reihenfolge so, dass Kreuzprodukt nach aussen zeigt
            def add(p, q, w, uvs, ns):
                if np.dot(np.cross(np.subtract(q, p), np.subtract(w, p)), ns[0]) < 0:
                    q, w = w, q
                    uvs = (uvs[0], uvs[2], uvs[1])
                    ns = (ns[0], ns[2], ns[1])
                m.tri(p, q, w, uvs, ns)
            if abs(ra) > 1e-6:
                add(A, B, C, ((u0, v0), (u1, v0), (u1, v1)), (nA, nB, nC))
            if abs(rb) > 1e-6 or abs(ra) > 1e-6:
                add(A, C, D, ((u0, v0), (u1, v1), (u0, v1)), (nA, nC, nD))
    if caps:
        for (r, y), sign in ((prof[0], -1), (prof[-1], 1)):
            if abs(r) < 1e-6:
                continue
            pts = [P3(r, y, a) for a in angs[:-1 if full else None]]
            if not full:
                pts.append((cx, y, cz))
            flat_face(m, pts, (0, sign, 0))
    if not full and ends:
        for a, sign in ((a0, -1), (a1, 1)):
            nrm = (-math.sin(a) * sign, 0, math.cos(a) * sign)
            for k in range(L - 1):
                (ra, ya), (rb, yb) = prof[k], prof[k + 1]
                quad = [(cx, ya, cz), P3(ra, ya, a), P3(rb, yb, a), (cx, yb, cz)]
                flat_face(m, [q for q in quad], nrm)
    return m


def cyl(r, y0, y1, cx=0.0, cz=0.0, seg=SEG, a0=0.0, a1=2 * math.pi):
    return revolve([(r, y0), (r, y1)], a0, a1, seg, cx, cz)


def ring_sector(r0, r1, y0, y1, a0, a1, cx, cz, seg=SEG):
    """Ringstueck (Viertelkreis-Bogen u. a.): aussen glatt, innen glatt, Deckel/Enden eben"""
    m = Mesh()
    n = max(2, int(round(seg * (a1 - a0) / (2 * math.pi))))
    angs = [a0 + (a1 - a0) * k / n for k in range(n + 1)]
    def p(r, y, a):
        return (cx + r * math.cos(a), y, cz + r * math.sin(a))
    for s in range(n):
        aa, ab = angs[s], angs[s + 1]
        for r, out in ((r1, 1), (r0, -1)):
            if r < 1e-6:
                continue
            na = tuple(np.array((math.cos(aa), 0, math.sin(aa))) * out)
            nb = tuple(np.array((math.cos(ab), 0, math.sin(ab))) * out)
            A, B, C, D = p(r, y0, aa), p(r, y0, ab), p(r, y1, ab), p(r, y1, aa)
            u0, u1 = 0.25 + 0.5 * s / n, 0.25 + 0.5 * (s + 1) / n
            for tri, uvs, ns in (((A, B, C), ((u0, 0), (u1, 0), (u1, 1)), (na, nb, nb)), ((A, C, D), ((u0, 0), (u1, 1), (u0, 1)), (na, nb, na))):
                a_, b_, c_ = tri
                if np.dot(np.cross(np.subtract(b_, a_), np.subtract(c_, a_)), ns[0]) < 0:
                    b_, c_ = c_, b_
                    uvs = (uvs[0], uvs[2], uvs[1])
                    ns = (ns[0], ns[2], ns[1])
                m.tri(a_, b_, c_, uvs, ns)
        for y, sgn in ((y0, -1), (y1, 1)):
            flat_face(m, [p(r0, y, aa), p(r1, y, aa), p(r1, y, ab), p(r0, y, ab)], (0, sgn, 0))
    for a, sgn in ((a0, -1), (a1, 1)):
        flat_face(m, [p(r0, y0, a), p(r1, y0, a), p(r1, y1, a), p(r0, y1, a)], (-math.sin(a) * sgn, 0, math.cos(a) * sgn))
    return m


# ---------------------------------------------------------------- Teile
# Koordinaten: x = Breite, z = Tiefe (vorn = -z, die Schraege faellt nach vorn), y = Hoehe ab 0; Teil mittig auf dem Ursprung
def brick(w, d, h):
    return box(-w * P / 2, w * P / 2, 0, h, -d * P / 2, d * P / 2)


def slope(w, d, h, lip=1.6, top=1, inverted=False):
    """Schraege: hinten 'top' Noppen flach oben, faellt nach vorn bis zur Lippe 'lip'; umgekehrt: Schraege unten"""
    z0, z1 = -d * P / 2, d * P / 2
    zt = z1 - top * P
    if not inverted:
        prof = [(z0, 0), (z1, 0), (z1, h), (zt, h), (z0, lip)]
    else:
        prof = [(zt, 0), (z1, 0), (z1, h), (z0, h), (z0, h - lip)]
    return extrude_profile(prof, -w * P / 2, w * P / 2)


def cheese(w, d):
    """flache Schraege 2/3 Stein hoch ueber die ganze Tiefe"""
    return extrude_profile([(-d * P / 2, 0), (d * P / 2, 0), (d * P / 2, 2 * PL), (-d * P / 2, 0.4)], -w * P / 2, w * P / 2)


def ridge(w, d, h, lip=1.6, flat=0.0):
    """Doppelschraege (First) entlang x"""
    z0, z1 = -d * P / 2, d * P / 2
    return extrude_profile([(z0, 0), (z1, 0), (z1, lip), (flat / 2, h), (-flat / 2, h), (z0, lip)], -w * P / 2, w * P / 2)


def corner_convex(n, h, lip=1.6):
    """Aussenecke: zwei Schraegen treffen sich (Walmdach-Ecke); hinten rechts die hohe Ecke"""
    a = n * P / 2
    t = a - P
    return hull([(-a, 0, -a), (a, 0, -a), (a, 0, a), (-a, 0, a), (-a, lip, -a), (a, lip, -a), (-a, lip, a), (a, h, a), (t, h, a), (a, h, t), (t, h, t)])


def corner_concave(n, h, lip=1.6):
    """Innenecke: zwei Schraegen als Kehle (Vereinigung zweier Schraegen)"""
    a = n * P / 2
    s1 = extrude_profile([(-a, 0), (a, 0), (a, h), (a - P, h), (-a, lip)], -a, a)
    s2 = hull([(x, y, z) for (x, y) in [(-a, 0), (a, 0), (a, h), (a - P, h), (-a, lip)] for z in (-a, a)])
    return union(s1, s2)


def pyramid(n, h, lip=1.6, top=0.0):
    a, t = n * P / 2, top / 2
    return hull([(sx * a, 0, sz * a) for sx in (-1, 1) for sz in (-1, 1)] + [(sx * a, lip, sz * a) for sx in (-1, 1) for sz in (-1, 1)] +
                [(sx * t, h, sz * t) for sx in (-1, 1) for sz in (-1, 1)])


def curved(w, d, h, lip=1.6, top=0.0, double=False, inverted=False):
    """gebogene Schraege (Viertelkreis-Bogen nach vorn) bzw. doppelt (Bogen-Dach)"""
    z0, z1 = -d * P / 2, d * P / 2
    m = Mesh()
    run = (z1 - z0) - top * P
    rise = h - lip
    N = 10
    if double:
        pts = [(z0 + (z1 - z0) * t, lip + rise * math.sin(math.pi * t)) for t in [k / N for k in range(N + 1)]]
        prof = [(z0, 0), (z1, 0)] + list(reversed(pts))
    else:
        # Viertelkreis: vorn senkrecht, oben waagerecht (nach aussen gewoelbt)
        pts = [(z0 + run * (1 - math.cos(t * math.pi / 2)), lip + rise * math.sin(t * math.pi / 2)) for t in [k / N for k in range(N + 1)]]
        prof = ([(z0, 0), (z1, 0), (z1, h)] if top > 0 else [(z0, 0), (z1, 0)]) + list(reversed(pts))
    if inverted:
        prof = [(z, h - y) for (z, y) in prof]
    # glatte Bogenflaeche: Streifen, dazu ebene Enden
    xs = (-w * P / 2, w * P / 2)
    curve = pts if not inverted else [(z, h - y) for (z, y) in pts]
    for k in range(len(curve) - 1):
        (za, ya), (zb, yb) = curve[k], curve[k + 1]
        def nrm(i):
            i0, i1 = max(0, i - 1), min(len(curve) - 1, i + 1)
            tz, ty = curve[i1][0] - curve[i0][0], curve[i1][1] - curve[i0][1]
            nz, ny = -ty, tz
            if inverted:
                nz, ny = -nz, -ny
            if ny < 0 and not inverted:
                nz, ny = -nz, -ny
            return tuple(unit((0, ny, nz)))
        na, nb = nrm(k), nrm(k + 1)
        A, B, C, D = (xs[0], ya, za), (xs[1], ya, za), (xs[1], yb, zb), (xs[0], yb, zb)
        v0, v1 = 0.25 + 0.5 * k / len(curve), 0.25 + 0.5 * (k + 1) / len(curve)
        for tri, uvs, ns in (((A, B, C), ((0, v0), (1, v0), (1, v1)), (na, na, nb)), ((A, C, D), ((0, v0), (1, v1), (0, v1)), (na, nb, nb))):
            a_, b_, c_ = tri
            if np.dot(np.cross(np.subtract(b_, a_), np.subtract(c_, a_)), ns[0]) < 0:
                b_, c_ = c_, b_
                uvs = (uvs[0], uvs[2], uvs[1])
                ns = (ns[0], ns[2], ns[1])
            m.tri(a_, b_, c_, uvs, ns)
    # Seiten (Profil, konvex) und die ebenen Flaechen des Profils
    for x, sgn in ((xs[0], -1), (xs[1], 1)):
        flat_face(m, [(x, y, z) for (z, y) in prof], (sgn, 0, 0))
    ring = prof + [prof[0]]
    for k in range(len(prof)):
        (za, ya), (zb, yb) = ring[k], ring[k + 1]
        if (za, ya) in curve and (zb, yb) in curve:
            continue
        nz, ny = (yb - ya), -(zb - za)
        # nach aussen: weg vom Schwerpunkt
        cz = sum(z for z, _ in prof) / len(prof)
        cy = sum(y for _, y in prof) / len(prof)
        if ((za + zb) / 2 - cz) * nz + ((ya + yb) / 2 - cy) * ny < 0:
            nz, ny = -nz, -ny
        flat_face(m, [(xs[0], ya, za), (xs[1], ya, za), (xs[1], yb, zb), (xs[0], yb, zb)], (0, ny, nz))
    return m


def wedge_plate(w, d, h, side, cut=None):
    """Keilplatte (Fluegel): Rechteck mit einer schraegen Seite; side = 'L'/'R'/'C' (Spitze mittig)"""
    a, b = w * P / 2, d * P / 2
    tip = P / 2 if cut is None else cut * P / 2
    if side == 'R':
        fp = [(-a, b), (a, b), (a, -b), (a - tip * 2, -b)]
    elif side == 'L':
        fp = [(-a, b), (a, b), (-a + tip * 2, -b), (-a, -b)]
    else:
        fp = [(-a, b), (a, b), (tip, -b), (-tip, -b)]
    return hull([(x, y, z) for (x, z) in fp for y in (0, h)])


def wedge_corner(n, h):
    """Platte mit abgeschnittener Ecke (vorn rechts)"""
    a = n * P / 2
    cut = (n - 1) * P   # Schnitt ueber n-1 Noppen (2x2: von Seitenmitte zu Seitenmitte)
    fp = [(-a, -a), (a - cut, -a), (a, -a + cut), (a, a), (-a, a)]
    return hull([(x, y, z) for (x, z) in fp for y in (0, h)])


def arch(w, h, top=PL, depth=1, legs=1.0, curve=True):
    """Bogen: Spannweite w Noppen, Hoehe h (Einheiten), oben 'top' stark, Fuesse 'legs' Noppen breit; Bogen innen rund"""
    a = w * P / 2
    d = depth * P / 2
    inner = a - legs * P
    m = Mesh()
    m.merge(box(-a, -inner, 0, h - top, -d, d))
    m.merge(box(inner, a, 0, h - top, -d, d))
    rise = min(h - top, inner * 1.0)
    base = h - top - rise
    N = 12
    for k in range(N):
        x0 = -inner + 2 * inner * k / N
        x1 = -inner + 2 * inner * (k + 1) / N
        def ay(x):
            t = x / inner
            return base + rise * math.sqrt(max(0.0, 1 - t * t)) if curve else base + rise * (1 - abs(t))
        m.merge(hull([(x0, ay(x0), -d), (x1, ay(x1), -d), (x0, ay(x0), d), (x1, ay(x1), d), (x0, h, -d), (x1, h, -d), (x0, h, d), (x1, h, d)]))
    return m


def panel(w, h, d=1, wall=1.0):
    """Paneel: Bodenplatte + duenne Wand hinten"""
    a, b = w * P / 2, d * P / 2
    return union(box(-a, a, 0, PL, -b, b), box(-a, a, PL, h, b - wall, b))


def panel_corner(n, h, wall=1.0):
    a = n * P / 2
    return union(box(-a, a, 0, PL, -a, a), box(-a, a, PL, h, a - wall, a), box(a - wall, a, PL, h, -a, a - wall))


def frame(w, h, d=1, side=1.2, top=PL, bottom=PL):
    """Fenster-/Tuerrahmen: Rahmen um eine Oeffnung (bottom=0: Tuer)"""
    a, b = w * P / 2, d * P / 2
    parts = [box(-a, -a + side, 0, h, -b, b), box(a - side, a, 0, h, -b, b), box(-a + side, a - side, h - top, h, -b, b)]
    if bottom > 0:
        parts.append(box(-a + side, a - side, 0, bottom, -b, b))
    return union(*parts)


def fence(w, h):
    a = w * P / 2
    parts = [box(-a, a, 0, PL, -P / 2, P / 2)]
    n = w
    for k in range(n + 1):
        x = -a + 0.8 + (2 * a - 1.6) * k / n
        parts.append(cyl(0.8, PL, h, x, 0, 8))
    parts.append(box(-a, a, h - 1.6, h, -0.8, 0.8))
    parts.append(box(-a, a, (PL + h) / 2 - 0.6, (PL + h) / 2 + 0.6, -0.6, 0.6))
    return union(*parts)


def lattice(w, h):
    a = w * P / 2
    parts = [box(-a, a, 0, PL, -P / 2, P / 2), box(-a, a, h - 1.2, h, -0.6, 0.6), box(-a, -a + 1.2, PL, h, -0.6, 0.6), box(a - 1.2, a, PL, h, -0.6, 0.6)]
    k = 1
    while -a + k * 4 < a - 1:
        x = -a + k * 4
        parts.append(box(x - 0.4, x + 0.4, PL, h, -0.4, 0.4))
        k += 1
    for y in np.arange(PL + 4, h - 2, 4):
        parts.append(box(-a, a, y - 0.4, y + 0.4, -0.4, 0.4))
    return union(*parts)


def grille(w, d):
    a, b = w * P / 2, d * P / 2
    parts = [box(-a, a, 0, PL * 0.5, -b, b)]
    n = int(w * 2)
    for k in range(n):
        x = -a + (k + 0.5) * (2 * a / n)
        parts.append(box(x - 1.4, x + 1.4, PL * 0.5, PL, -b, b))
    return union(*parts)


def liftarm(n, thick=True):
    """Balken mit runden Enden (Lochbalken ohne Loecher)"""
    hh = 7.2 if thick else 3.6
    L = (n - 1) * P
    r = 3.9
    parts = [box(-L / 2, L / 2, 0, hh, -r, r)]
    for x in (-L / 2, L / 2):
        parts.append(revolve([(r, 0), (r, hh)], 0, 2 * math.pi, 16, x, 0))
    # Loch-Andeutung: flache Scheiben (dunkle Fuge ueber die Textur)
    return union(*parts)


def liftarm_l(n1, n2):
    hh, r = 7.2, 3.9
    L1, L2 = (n1 - 1) * P, (n2 - 1) * P
    return union(box(0, L1, 0, hh, -r, r), box(-r, r, 0, hh, -L2, 0), cyl(r, 0, hh, 0, 0, 16), cyl(r, 0, hh, L1, 0, 16), cyl(r, 0, hh, 0, -L2, 16))


def axle(n):
    L = n * P
    return union(box(-L / 2, L / 2, 0, 4.8, -0.9, 0.9), box(-L / 2, L / 2, 1.5, 3.3, -2.4, 2.4))


def bracket(w1, d1, w2, h2):
    """Winkel: Platte w1 x d1 + senkrechte Platte w2 hoch h2 (Stein-Einheiten) vorn"""
    a, b = w1 * P / 2, d1 * P / 2
    a2 = w2 * P / 2
    return union(box(-a, a, 0, PL, -b, b), box(-a2, a2, 0, h2 * P, -b - PL, -b))


def corner_l(n, h):
    a = n * P / 2
    return union(box(-a, a, 0, h, 0, a), box(-a, 0, 0, h, -a, 0))


def round_plate(n, h):
    return cyl(n * P / 2, 0, h)


def quarter(n, h):
    """Viertelkreis (Ecke mittig im Ursprung des Teils)"""
    r = n * P
    return revolve([(r, 0), (r, h)], 0, math.pi / 2, SEG, -r / 2, -r / 2)


def macaroni(n, h, width=1):
    r1 = n * P
    r0 = r1 - width * P
    return ring_sector(r0, r1, 0, h, 0, math.pi / 2, -r1 / 2, -r1 / 2)


def cone(n, h, top=0.0):
    r = n * P / 2
    return revolve([(r, 0), (max(top, 0.0), h)] if top > 0 else [(r, 0), (0, h)], seg=SEG)


def dome(n, flat=0.0):
    r = n * P / 2
    prof = [(r, 0)] + [(r * math.cos(t), r * math.sin(t)) for t in [math.pi / 2 * k / 8 for k in range(1, 9)]]
    prof[-1] = (0.0, r)
    return revolve(prof, seg=SEG)


def dish(n):
    """flache Schale (umgedrehte Radarschuessel): flache Kugelkappe"""
    r = n * P / 2
    depth = r * 0.3
    prof = [(r, 0.0)] + [(r * math.cos(t), depth * math.sin(t)) for t in [math.pi / 2 * k / 6 for k in range(1, 7)]]
    prof[-1] = (0.0, depth)
    return revolve(prof, seg=SEG)


def tyre(rad, width):
    """Reifen: runder Querschnitt aussen, Felge innen"""
    w = width * P / 2
    rr = rad * P
    prof = [(rr * 0.55, -w), (rr * 0.85, -w), (rr * 0.97, -w * 0.75), (rr, -w * 0.3), (rr, w * 0.3), (rr * 0.97, w * 0.75), (rr * 0.85, w), (rr * 0.55, w)]
    m = revolve([(r, y) for r, y in prof], seg=SEG, caps=True)
    # Achse liegt quer (x): Drehkoerper um y erzeugt -> y und x tauschen
    out = Mesh()
    for (a, b, c, uv, ns) in m.T:
        pa, pb, pc = (m.P[a], m.P[b], m.P[c])
        sw = lambda p: (p[1], p[0] + rr, p[2])
        swn = lambda n: (n[1], n[0], n[2])
        out.tri(sw(pa), sw(pc), sw(pb), (uv[0], uv[2], uv[1]), (swn(ns[0]), swn(ns[2]), swn(ns[1])))
    return out


def bar(n, r=1.6):
    return cyl(r, 0, n * P, seg=12)


def column(n, h):
    r = n * P / 2
    return union(box(-r, r, 0, PL, -r, r), cyl(r * 0.8, PL, h - PL, seg=SEG), box(-r, r, h - PL, h, -r, r))


def antenna(h):
    return union(cyl(1.6, 0, 2.0, seg=12), revolve([(1.0, 2.0), (0.35, h)], seg=12))


# ---------------------------------------------------------------- Spezialteile (Nutzer 06.12. 18:47 "auch solche Formen wie der
# Ueberrollschutz vom Cockpit, die Satellitenschuessel, die ausgefallenen Komplettformen, der Bohrkopf mit Rillen")
def transform(m, R, t=(0.0, 0.0, 0.0)):
    """Netz drehen (3x3) und verschieben; Dreiecke behalten die Aussenseite (bei Spiegelung umdrehen)"""
    R = np.asarray(R, float)
    flip = np.linalg.det(R) < 0
    out = Mesh()
    for a, b, c, uv, ns in m.T:
        pa, pb, pc = (tuple(R @ np.array(m.P[i]) + np.array(t)) for i in (a, b, c))
        na, nb, nc = (tuple(R @ np.array(n)) for n in ns)
        if flip:
            out.tri(pa, pc, pb, (uv[0], uv[2], uv[1]), (na, nc, nb))
        else:
            out.tri(pa, pb, pc, uv, (na, nb, nc))
    return out


ROT_Y_TO_FRONT = [[1, 0, 0], [0, 0, 1], [0, -1, 0]]   # Achse y -> vorn (-z)


def strut(p0, p1, r=0.8, sides=8):
    """Strebe (Rohr) zwischen zwei Punkten, glatte Seiten, flache Enden"""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    ax = p1 - p0
    L = np.linalg.norm(ax)
    if L < 1e-6:
        return Mesh()
    ax = ax / L
    helper = np.array([0, 1, 0]) if abs(ax[1]) < 0.9 else np.array([1, 0, 0])
    u = unit(np.cross(ax, helper))
    v = np.cross(ax, u)
    m = Mesh()
    ring = [u * math.cos(2 * math.pi * k / sides) + v * math.sin(2 * math.pi * k / sides) for k in range(sides)]
    for k in range(sides):
        n0, n1 = ring[k], ring[(k + 1) % sides]
        A, B = p0 + r * n0, p0 + r * n1
        C, D = p1 + r * n1, p1 + r * n0
        u0, u1 = 0.25 + 0.5 * k / sides, 0.25 + 0.5 * (k + 1) / sides
        for tri, uvs, ns in (((A, B, C), ((u0, 0), (u1, 0), (u1, 1)), (n0, n1, n1)), ((A, C, D), ((u0, 0), (u1, 1), (u0, 1)), (n0, n1, n0))):
            a_, b_, c_ = tri
            if np.dot(np.cross(b_ - a_, c_ - a_), ns[0]) < 0:
                b_, c_ = c_, b_
                uvs = (uvs[0], uvs[2], uvs[1])
                ns = (ns[0], ns[2], ns[1])
            m.tri(a_, b_, c_, uvs, tuple(tuple(n) for n in ns))
    flat_face(m, [p0 + r * n for n in ring], -ax)
    flat_face(m, [p1 + r * n for n in ring], ax)
    return m


def roll_cage(w, d, h, arch=True):
    """Ueberrollkaefig: Rahmen aus Rohren ueber w x d Noppen - Ecksaeulen, oberer Rahmen, X-Streben an den Seiten, Boegen oben"""
    a, b = w * P / 2 - 0.8, d * P / 2 - 0.8
    ti = 0.55   # oben eingezogen
    top = [(-a * ti, h, -b * 0.7), (a * ti, h, -b * 0.7), (a * ti, h, b * 0.85), (-a * ti, h, b * 0.85)]
    base = [(-a, 0.8, -b), (a, 0.8, -b), (a, 0.8, b), (-a, 0.8, b)]
    mid = [((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) for (x0, y0, z0), (x1, y1, z1) in zip(base, top)]
    parts = []
    for k in range(4):
        parts.append(strut(base[k], top[k]))
        parts.append(strut(base[k], base[(k + 1) % 4]))
        parts.append(strut(top[k], top[(k + 1) % 4]))
        # X-Streben je Seite
        parts.append(strut(base[k], top[(k + 1) % 4], 0.6))
        parts.append(strut(base[(k + 1) % 4], top[k], 0.6))
    if arch:
        N = 6
        for z in (-b * 0.2, b * 0.4):
            pts = [(a * ti * math.cos(math.pi * i / N), h + (h * 0.18) * math.sin(math.pi * i / N), z) for i in range(N + 1)]
            for i in range(N):
                parts.append(strut(pts[i], pts[i + 1], 0.6))
    for q in mid:
        parts.append(revolve([(1.2, q[1] - 0.8), (1.2, q[1] + 0.8)], seg=8, cx=q[0], cz=q[2]))   # Gelenk-Muffen
    return union(*parts)


def sat_dish(n, stand=True):
    """Satellitenschuessel: hohle Schale (Innenseite gewoelbt nach oben), Mittelstab mit Empfaenger, kurzer Fuss"""
    R = n * P / 2
    D = R * 0.32
    th = 0.9
    N = 8
    outer = [(R * k / N, D * (k / N) ** 2) for k in range(N + 1)]
    inner = [(R * k / N, D * (k / N) ** 2 + th) for k in range(N, -1, -1)]
    prof = [(0.0, 0.0)] + outer[1:] + [(R, D + th)] + inner[1:]
    base = 3.2 if stand else 0.0
    m = revolve([(r, y + base) for r, y in prof], seg=SEG, caps=False)
    parts = [m, strut((0, base + th, 0), (0, base + D * 1.7, 0), 0.6, 8), revolve([(1.6, base + D * 1.7), (1.0, base + D * 1.7 + 2.0), (0.0, base + D * 1.7 + 2.2)], seg=12)]
    if stand:
        parts.append(revolve([(2.0, 0.0), (2.0, 1.2), (1.2, 1.6), (1.2, base)], seg=16))
    return union(*parts)


def drill(rb, L, grooves=3, turns=1.6):
    """Bohrkopf mit Rillen: Kegel mit schraubenfoermigen Rillen, Spitze nach vorn (-z), hinten flacher Anschluss"""
    rows, cols = 26, 36
    m = Mesh()
    def radius(y, th):
        f = y / L
        r0 = rb * (1 - f) ** 0.85 + 0.25 * (1 - f)
        g = 0.5 + 0.5 * math.cos(grooves * th - 2 * math.pi * turns * f)
        return max(0.05, r0 * (1 - 0.22 * g ** 3))
    def pt(i, j):
        y = L * i / rows
        th = 2 * math.pi * j / cols
        r = radius(y, th) if i < rows else 0.0
        return np.array((r * math.cos(th), y, r * math.sin(th)))
    G = [[pt(i, j) for j in range(cols + 1)] for i in range(rows + 1)]
    def nrm(i, j):
        i0, i1 = max(0, i - 1), min(rows, i + 1)
        j0, j1 = (j - 1) % cols, (j + 1) % cols
        du = G[i][j1] - G[i][j0]
        dv = G[i1][j] - G[i0][j]
        n = unit(np.cross(du, dv))
        radial = np.array((G[i][j][0], 0, G[i][j][2]))
        if np.dot(n, radial) + n[1] * 0.0 < 0:
            n = -n
        return tuple(n)
    for i in range(rows):
        for j in range(cols):
            A, B, C, D = G[i][j], G[i][j + 1], G[i + 1][j + 1], G[i + 1][j]
            nA, nB, nC, nD = nrm(i, j), nrm(i, (j + 1) % cols), nrm(i + 1, (j + 1) % cols), nrm(i + 1, j)
            u0, u1, v0, v1 = 0.25 + 0.5 * j / cols, 0.25 + 0.5 * (j + 1) / cols, i / rows, (i + 1) / rows
            for tri, uvs, ns in (((A, B, C), ((u0, v0), (u1, v0), (u1, v1)), (nA, nB, nC)), ((A, C, D), ((u0, v0), (u1, v1), (u0, v1)), (nA, nC, nD))):
                a_, b_, c_ = tri
                if np.linalg.norm(np.cross(b_ - a_, c_ - a_)) < 1e-9:
                    continue
                if np.dot(np.cross(b_ - a_, c_ - a_), ns[0]) < 0:
                    b_, c_ = c_, b_
                    uvs = (uvs[0], uvs[2], uvs[1])
                    ns = (ns[0], ns[2], ns[1])
                m.tri(a_, b_, c_, uvs, ns)
    flat_face(m, [G[0][j] for j in range(cols)], (0, -1, 0))
    m = union(m, revolve([(rb * 0.55, -3.2), (rb * 0.55, 0.0)], seg=16))   # Anschluss hinten
    return transform(m, ROT_Y_TO_FRONT, (0, rb, 0))


def hose(n, r=1.6, ribs=True):
    """Schlauch/Wellrohr gerade (Laenge n Noppen, quer entlang x)"""
    L = n * P
    k = int(L / 1.6)
    prof = []
    for i in range(k * 2 + 1):
        y = L * i / (k * 2)
        prof.append(((r if i % 2 == 0 else r * 0.82) if ribs else r, y))
    m = revolve(prof, seg=12)
    return transform(m, [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (-L / 2, r, 0))


def gear(teeth, thick=3.6):
    """Zahnrad: Grundscheibe + Zaehne (je ein konvexes Prisma)"""
    R = teeth * 0.5   # Teilkreis wie bei Technik-Zahnraedern (8 Zaehne ~ 1 Noppe)
    root = R - 0.6
    parts = [revolve([(root, 0), (root, thick)], seg=max(16, teeth * 2))]
    for k in range(teeth):
        a = 2 * math.pi * k / teeth
        da = math.pi / teeth * 0.55
        pts = []
        for rr, aa in ((root - 0.2, a - da), (root - 0.2, a + da), (R + 0.6, a + da * 0.55), (R + 0.6, a - da * 0.55)):
            for y in (0, thick):
                pts.append((rr * math.cos(aa), y, rr * math.sin(aa)))
        parts.append(hull(pts))
    m = union(*parts)
    return transform(m, [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (-thick / 2, R + 0.6, 0))   # steht hochkant (Achse x)


def headlight():
    """Scheinwerfer-Stein 1x1: Wuerfel mit runder Linse vorn"""
    return union(brick(1, 1, H), transform(revolve([(2.6, 0.0), (2.6, 0.9), (2.0, 1.4)], seg=16), ROT_Y_TO_FRONT, (0, H / 2, -P / 2)))


def exhaust(h):
    """Auspuffrohr senkrecht mit Trichter oben"""
    return revolve([(1.6, 0.0), (1.6, h - 3.0), (2.4, h), (1.9, h), (1.2, h - 2.0)], seg=12, caps=True)


def canopy(w, d, h):
    """Cockpit-Haube: halbe Kapsel (fuer Glas/Kristall), vorn rund"""
    a, b = w * P / 2, d * P / 2
    # Kapsel: hinten senkrecht (z = +b), nach vorn gerundet (Viertelellipse ueber die Tiefe)
    pts = []
    for i in range(10):
        t = math.pi / 2 * i / 9
        z = b - 2 * b * math.sin(t)
        s = math.cos(t * 0.999) ** 0.5
        for j in range(13):
            u = math.pi * j / 12
            pts.append((a * math.cos(u) * s, h * math.sin(u) * s, z))
            pts.append((a * math.cos(u) * s, 0.0, z))
    return hull(pts)


def propeller(n, blades=3):
    """Propeller: Nabe + flache, verdrehte Blaetter (Achse vorn)"""
    R = n * P / 2
    parts = [revolve([(1.4, 0.0), (1.4, 2.4), (0.6, 3.2), (0.0, 3.3)], seg=12)]
    for k in range(blades):
        a = 2 * math.pi * k / blades
        ca, sa = math.cos(a), math.sin(a)
        pts = []
        for rr, wd, tw in ((1.0, 2.2, 0.5), (R, 1.2, 0.15)):
            for side in (-1, 1):
                for th in (0.0, 0.7):
                    lx = rr
                    lz = side * wd / 2
                    ly = 1.2 + th + side * tw * wd
                    pts.append((lx * ca - lz * sa, ly, lx * sa + lz * ca))
        parts.append(hull(pts))
    m = union(*parts)
    return transform(m, ROT_Y_TO_FRONT, (0, R, 0))


def turntable(n):
    return union(revolve([(n * P / 2, 0), (n * P / 2, PL)], seg=SEG), revolve([(n * P / 2 - 1.0, PL), (n * P / 2 - 1.0, 2 * PL)], seg=SEG))


# ---------------------------------------------------------------- Katalog

# ---------------------------------------------------------------- (10.12.) weitere Familien nach den Katalogen (Wunsch 07.12. 18:10 "alle
# Klemmbausteinformen noch nachliefern ... rebrickable.com/parts und bricklink catalogTree ... auch wenn es sehr sehr viele Teile sind"):
# Fliesen, Traeger und Kraene, Behaelter, Felsen, Leitern und Treppen, Scharniere, Windschutzscheiben, Fahrzeugteile, Fluegel,
# Mauer- und Profilsteine, Fahnen und Schilder, Pflanzen, Technik-Verbinder. Eigene Geometrie nach den ueblichen Massen, ohne Noppen.
def tile(w, d):
    """Fliese: flach mit umlaufender Fase oben (glatte Oberseite)"""
    a, b, c = w * P / 2, d * P / 2, 0.5
    return hull([(x, 0, z) for x in (-a, a) for z in (-b, b)] + [(x, PL - c, z) for x in (-a, a) for z in (-b, b)]
                + [(x, PL, z) for x in (-a + c, a - c) for z in (-b + c, b - c)])


def girder(w, h, d=1):
    """Gittertraeger: Ober-/Untergurt und diagonale Streben (Fachwerk) in der Ebene x-y"""
    a, b = w * P / 2, d * P / 2 - 1.0
    parts = []
    for z in (-b, b):
        parts.append(box(-a, a, 0, 1.6, z - 0.8, z + 0.8))
        parts.append(box(-a, a, h - 1.6, h, z - 0.8, z + 0.8))
        n = max(1, int(round(w)))
        for k in range(n):
            x0, x1 = -a + 2 * a * k / n, -a + 2 * a * (k + 1) / n
            parts.append(strut((x0, 1.6, z), (x1, h - 1.6, z), 0.6, 6) if k % 2 == 0 else strut((x0, h - 1.6, z), (x1, 1.6, z), 0.6, 6))
        parts.append(box(-a, -a + 1.6, 0, h, z - 0.8, z + 0.8))
        parts.append(box(a - 1.6, a, 0, h, z - 0.8, z + 0.8))
    if d > 1:
        for x in (-a + 0.8, a - 0.8):
            parts.append(box(x - 0.8, x + 0.8, 0, 1.6, -b, b))
            parts.append(box(x - 0.8, x + 0.8, h - 1.6, h, -b, b))
    return union(*parts)


def support_tri(h):
    """Stuetze 2x2 dreieckig (hohe Gitterstuetze): drei Ecksaeulen + Zickzack-Streben"""
    r = P * 0.85
    pts = [(r * math.cos(a), r * math.sin(a)) for a in (math.pi / 2, math.pi / 2 + 2.0944, math.pi / 2 + 4.1888)]
    parts = [box(-P, P, 0, PL, -P, P), box(-P, P, h - PL, h, -P, P)]
    for x, z in pts:
        parts.append(strut((x, PL, z), (x, h - PL, z), 0.8, 8))
    step = P * 1.2
    y = PL
    k = 0
    while y + step < h - PL:
        for i in range(3):
            (x0, z0), (x1, z1) = pts[i], pts[(i + 1) % 3]
            if k % 2:
                parts.append(strut((x0, y, z0), (x1, y + step, z1), 0.45, 6))
            else:
                parts.append(strut((x1, y, z1), (x0, y + step, z0), 0.45, 6))
        y += step; k += 1
    return union(*parts)


def crane_arm(n):
    """Kranausleger: Kastengitter 2x2, n Noppen lang, Rollenkopf vorn"""
    L = n * P
    s = P * 0.9
    parts = []
    for x in (-s, s):
        for y in (0.8, 2 * s - 0.8):
            parts.append(strut((x, y, L / 2), (x, y, -L / 2), 0.7, 6))
    k = 0
    z = L / 2
    while z > -L / 2 + 0.1:
        z2 = max(-L / 2, z - P * 1.5)
        for x in (-s, s):
            parts.append(strut((x, 0.8, z), (x, 2 * s - 0.8, z2) if k % 2 else (x, 2 * s - 0.8, z), 0.45, 6))
        parts.append(strut((-s, 2 * s - 0.8, z), (s, 2 * s - 0.8, z), 0.45, 6))
        parts.append(strut((-s, 0.8, z), (s, 0.8, z), 0.45, 6))
        z = z2; k += 1
    parts.append(transform(revolve([(2.6, -1.2), (2.6, 1.2)], seg=16), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, s, -L / 2)))
    return union(*parts)


def hook():
    parts = [box(-2.4, 2.4, 6.0, 10.0, -1.6, 1.6), strut((0, 6.0, 0), (0, 3.0, 0), 0.7, 8)]
    pts = [(0, 3.0, 0)] + [(2.2 * math.sin(a), 3.0 - 2.2 + 2.2 * math.cos(a) - 0.8, 0) for a in np.linspace(0.3, 4.4, 9)]
    for i in range(len(pts) - 1):
        parts.append(strut(pts[i], pts[i + 1], 0.7, 8))
    return union(*parts)


def winch(n):
    a = n * P / 2
    parts = [box(-a, a, 0, PL, -P, P), box(-a, -a + 1.6, PL, PL + 2 * P, -P * 0.8, P * 0.8), box(a - 1.6, a, PL, PL + 2 * P, -P * 0.8, P * 0.8)]
    parts.append(transform(revolve([(P * 0.6, -a + 1.6), (P * 0.75, -a + 2.4), (P * 0.75, a - 2.4), (P * 0.6, a - 1.6)], seg=16), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, PL + P, 0)))
    return union(*parts)


def crate(w, d, h):
    """Kiste: Kasten mit erhabenen Kanten und Diagonale vorn/hinten"""
    a, b = w * P / 2, d * P / 2
    parts = [box(-a + 0.6, a - 0.6, 0, h, -b + 0.6, b - 0.6)]
    e = 1.0
    for x in (-a, a - e):
        for z in (-b, b - e):
            parts.append(box(x, x + e, 0, h, z, z + e))
    for y in (0, h - e):
        parts.append(box(-a, a, y, y + e, -b, -b + e)); parts.append(box(-a, a, y, y + e, b - e, b))
        parts.append(box(-a, -a + e, y, y + e, -b, b)); parts.append(box(a - e, a, y, y + e, -b, b))
    for z in (-b + 0.3, b - 0.3):
        parts.append(strut((-a + 1, 1, z), (a - 1, h - 1, z), 0.5, 6))
    return union(*parts)


def barrel(n, h):
    r = n * P / 2 - 0.4
    prof = [(r * 0.86, 0), (r, h * 0.12), (r, h * 0.18), (r * 0.96, h * 0.2), (r * 0.98, h * 0.5), (r * 0.96, h * 0.8), (r, h * 0.82),
            (r, h * 0.88), (r * 0.86, h)]
    return revolve(prof, seg=SEG)


def chest(w, d):
    a, b, h = w * P / 2, d * P / 2, H
    parts = [box(-a, a, 0, h * 0.6, -b, b)]
    parts.append(transform(revolve([(b, -a), (b, a)], 0, math.pi, SEG), [[0, 1, 0], [0, 0, 1], [1, 0, 0]], (0, h * 0.6, 0)))
    parts.append(box(-1.2, 1.2, h * 0.3, h * 0.65, -b - 0.6, -b + 0.2))
    return union(*parts)


def cupboard(w, d, h):
    a, b, t = w * P / 2, d * P / 2, 0.8
    return union(box(-a, a, 0, t, -b, b), box(-a, a, h - t, h, -b, b), box(-a, -a + t, 0, h, -b, b), box(a - t, a, 0, h, -b, b),
                 box(-a, a, 0, h, b - t, b), box(-a + t, a - t, h / 2 - t / 2, h / 2 + t / 2, -b + 0.4, b))


def bucket(n):
    r0, r1, h = n * P / 2 * 0.8, n * P / 2, n * P * 0.9
    outer = [(r0, 0), (r1, h)]
    inner = [(r1 - 0.7, h), (r0 - 0.7, 0.8)]
    m = revolve(outer + inner, seg=SEG, caps=False)
    return union(m, revolve([(0.0, 0.0), (r0, 0.0)], seg=SEG, caps=False), revolve([(r0 - 0.7, 0.8), (0.0, 0.8)], seg=SEG, caps=False))


def tank(n, L):
    r = n * P / 2
    body = transform(revolve([(0.0, -L / 2 - r * 0.4), (r * 0.7, -L / 2 - r * 0.25), (r, -L / 2), (r, L / 2), (r * 0.7, L / 2 + r * 0.25), (0.0, L / 2 + r * 0.4)], seg=SEG),
                     [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, r + PL, 0))
    legs = [box(-r * 0.7, r * 0.7, 0, r * 0.6 + PL, z - 1.2, z + 1.2) for z in (-L / 3, L / 3)]
    return union(body, *legs)


def rock(w, d, h, seed, pts=40):
    """Felsbrocken: Punkte auf einer verbeulten Halbkugel (Ellipsoid w x d x h), konvexe Huelle - kantig wie Bruchstein"""
    rng = np.random.default_rng(seed)
    a, b = w * P / 2, d * P / 2
    P3 = []
    for _ in range(pts):
        th = rng.uniform(0, 2 * math.pi)
        ph = math.acos(rng.uniform(0.0, 1.0))           # 0 = oben, pi/2 = Rand
        k = rng.uniform(0.72, 1.0)
        x, z, y = math.sin(ph) * math.cos(th) * a * k, math.sin(ph) * math.sin(th) * b * k, math.cos(ph) * h * k
        P3.append((x, y, z))
    for k in range(8):
        th = 2 * math.pi * k / 8 + rng.uniform(-0.2, 0.2)
        P3.append((math.cos(th) * a * rng.uniform(0.8, 0.95), 0.0, math.sin(th) * b * rng.uniform(0.8, 0.95)))
    return hull(P3)


def rock_wall(w, h, seed):
    """Felswand: vorn zerklueftet, hinten eben (Hoehlenwaende, Rock-Raiders-Basen)"""
    rng = np.random.default_rng(seed)
    parts = []
    a = w * P / 2
    n = max(2, w // 3)
    for k in range(n):
        x0 = -a + 2 * a * k / n
        x1 = -a + 2 * a * (k + 1) / n
        hh = h * rng.uniform(0.75, 1.05)
        parts.append(rock((x1 - x0) / P * 1.6, 3.0, hh, seed * 31 + k, 36))
        parts[-1] = transform(parts[-1], np.eye(3), ((x0 + x1) / 2 + rng.uniform(-1, 1) * P * 0.3, 0, -P * 0.2))
    parts.append(box(-a, a, 0, h * 0.75, 0, P))
    return union(*parts)


def ladder(h, w=2):
    a = w * P / 2 - 0.9
    parts = [strut((-a, 0, 0), (-a, h, 0), 0.8, 6), strut((a, 0, 0), (a, h, 0), 0.8, 6)]
    y = 3.0
    while y < h - 1.0:
        parts.append(strut((-a, y, 0), (a, y, 0), 0.55, 6))
        y += 4.0
    return union(*parts)


def stairs(w, d, h):
    a, b = w * P / 2, d * P / 2
    n = max(2, int(round(h / 3.2)))
    parts = []
    for k in range(n):
        z0 = -b + 2 * b * k / n
        parts.append(box(-a, a, 0, h * (k + 1) / n, z0, b))
    return union(*parts)


def handrail(w, h):
    a = w * P / 2
    parts = [box(-a, a, 0, PL, -P / 2, P / 2)]
    for x in np.linspace(-a + 1, a - 1, max(2, w)):
        parts.append(strut((x, PL, 0), (x, h, 0), 0.6, 6))
    parts.append(strut((-a + 0.5, h, 0), (a - 0.5, h, 0), 0.8, 8))
    parts.append(strut((-a + 0.5, (PL + h) / 2, 0), (a - 0.5, (PL + h) / 2, 0), 0.5, 6))
    return union(*parts)


def hinge_plate(w, d, half=True):
    """Scharnierplatte: zwei Plattenhaelften mit Gelenkwalze dazwischen"""
    a, b = w * P / 2, d * P / 2
    parts = [box(-a, a, 0, PL, -b, -0.6), box(-a, a, 0, PL, 0.6, b)]
    parts.append(transform(revolve([(1.6, -a + 0.4), (1.6, a - 0.4)], seg=12), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, PL * 0.5, 0)))
    return union(*parts)


def hinge_brick(w):
    a = w * P / 2
    parts = [box(-a, a, 0, H * 0.6, -P / 2, P / 2)]
    for x in np.linspace(-a + 2, a - 2, max(2, w)):
        parts.append(transform(revolve([(2.4, -1.4), (2.4, 1.4)], seg=12), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (x, H * 0.6 + 2.0, 0)))
    return union(*parts)


def windscreen(w, d, h, curve=False):
    """Windschutzscheibe: schraeg stehende duenne Scheibe mit Seitenwangen und Fuss"""
    a, b, t = w * P / 2, d * P / 2, 0.9
    parts = [box(-a, a, 0, 1.6, -b, -b + P)]
    if not curve:
        parts.append(hull([(x, 1.6, z) for x in (-a, a) for z in (-b, -b + t * 1.5)] + [(x, h, z) for x in (-a + 0.5, a - 0.5) for z in (b - t, b)]))
    else:
        N = 6
        for k in range(N):
            x0, x1 = -a + 2 * a * k / N, -a + 2 * a * (k + 1) / N
            bulge0 = (1 - ((x0) / a) ** 2) * P * 0.6
            bulge1 = (1 - ((x1) / a) ** 2) * P * 0.6
            parts.append(hull([(x0, 1.6, -b - bulge0), (x1, 1.6, -b - bulge1), (x0, 1.6, -b - bulge0 + t), (x1, 1.6, -b - bulge1 + t),
                               (x0, h, b - t - bulge0 * 0.4), (x1, h, b - t - bulge1 * 0.4), (x0, h, b - bulge0 * 0.4), (x1, h, b - bulge1 * 0.4)]))
    for x in (-a, a - 1.0):
        parts.append(hull([(x, 1.6, -b), (x + 1.0, 1.6, -b), (x, 1.6, b), (x + 1.0, 1.6, b), (x, h, b - t), (x + 1.0, h, b - t), (x, h, b), (x + 1.0, h, b)]))
    return union(*parts)


def mudguard(w, d):
    """Kotfluegel: Platte mit halbrundem Radkasten (Ausschnitt nach unten)"""
    a, b = w * P / 2, d * P / 2
    R = min(b * 0.75, H * 1.1)
    parts = [box(-a, a, R + 0.2, R + PL, -b, b)]
    parts.append(transform(ring_sector(R, R + 1.4, -a, a, 0, math.pi, 0, 0, SEG), [[0, 1, 0], [0, 0, 1], [1, 0, 0]], (0, 0, 0)))
    parts.append(box(-a, a, 0, R + 0.2, -b, -R - 0.4)); parts.append(box(-a, a, 0, R + 0.2, R + 0.4, b))
    return union(*parts)


def boat_bow(w, d, h):
    a, b = w * P / 2, d * P / 2
    pts = []
    for z, f in ((b, 1.0), (b * 0.2, 1.0), (-b * 0.4, 0.8), (-b * 0.8, 0.45), (-b, 0.05)):
        pts += [(-a * f, h, z), (a * f, h, z), (-a * f * 0.55, 0, z * 0.95), (a * f * 0.55, 0, z * 0.95)]
    return hull(pts)


def vehicle_base(w, d):
    a, b = w * P / 2, d * P / 2
    parts = [box(-a, a, PL, 2 * PL, -b, b)]
    for z in (-b * 0.62, b * 0.62):
        for x in (-a, a - 1.0):
            parts.append(box(x, x + 1.0, 0, PL, z - P * 0.9, z + P * 0.9))
    return union(*parts)


def bumper(w):
    a = w * P / 2
    return union(box(-a, a, 0, PL, 0, P / 2), hull([(x, PL * 0.2, z) for x in (-a, a) for z in (-P / 2, 0)] + [(x, PL * 0.8, z) for x in (-a + 1, a - 1) for z in (-P / 2, 0)]))


def wing(w, d, side):
    """Fluegelplatte: Wurzel am vollen Rand, Spitze gepfeilt und schmal"""
    a, b = w * P / 2, d * P / 2
    sx = -1 if side == 'L' else 1
    root = [(-a * sx, z) for z in (-b, b)]
    tipz0, tipz1 = b * 0.2, b
    tip = [(a * sx, tipz0), (a * sx, tipz1)]
    pts = [(x, y, z) for (x, z) in root + tip for y in (0, PL)]
    return hull(pts)


def fin(d, h):
    b = d * P / 2
    return union(box(-P / 2, P / 2, 0, PL, -b, b), hull([(x, PL, z) for x in (-0.6, 0.6) for z in (-b, b)] + [(x, h, z) for x in (-0.6, 0.6) for z in (b * 0.3, b)]))


def log_brick(w, hh=1):
    """Palisadenstein: liegende Halbrundstaemme uebereinander"""
    a = w * P / 2
    parts = [box(-a, a, 0, hh * H, -P / 2 + 1.4, P / 2)]
    for k in range(int(hh * 3)):
        yc = (k + 0.5) * hh * H / (hh * 3)
        parts.append(transform(revolve([(hh * H / (hh * 3) * 0.55, -a), (hh * H / (hh * 3) * 0.55, a)], seg=10), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, yc, -P / 2 + 1.6)))
    return union(*parts)


def masonry(w, hh=1):
    """Profilstein mit Mauerwerk: vorn erhabene Ziegel im Verband"""
    a = w * P / 2
    parts = [box(-a, a, 0, hh * H, -P / 2 + 0.6, P / 2)]
    rows = int(hh * 3)
    rh = hh * H / rows
    for r in range(rows):
        off = (P if r % 2 else 0)
        x = -a - off
        while x < a:
            x0, x1 = max(-a, x + 0.25), min(a, x + 2 * P - 0.25)
            if x1 - x0 > 0.6:
                parts.append(box(x0, x1, r * rh + 0.25, (r + 1) * rh - 0.25, -P / 2, -P / 2 + 0.6))
            x += 2 * P
    return union(*parts)


def bow_brick(w):
    """Stein mit Bogen: Stein, unten bogenfoermig ausgeschnitten (Halbkreis-Fenster)"""
    a = w * P / 2
    R = a - 1.2
    parts = [box(-a, a, R, max(H, R + 1.2) + PL, -P / 2, P / 2)]
    parts.append(box(-a, -a + 1.2, 0, R, -P / 2, P / 2)); parts.append(box(a - 1.2, a, 0, R, -P / 2, P / 2))
    parts.append(transform(ring_sector(R, R + 0.01 + 1.2, -P / 2, P / 2, 0, math.pi, 0, 0, SEG), [[1, 0, 0], [0, 0, 1], [0, 1, 0]], (0, 0, 0)))
    return union(*parts)


def flag(w, h):
    a = w * P
    pole = strut((0, 0, 0), (0, h, 0), 0.7, 8)
    cloth = box(0.7, 0.7 + a, h - a * 0.7, h - 0.5, -0.3, 0.3)
    return union(pole, cloth, revolve([(1.6, 0), (1.6, PL)], seg=12))


def pennant(h):
    pole = strut((0, 0, 0), (0, h, 0), 0.6, 8)
    tri = hull([(0.6, h - 0.5, -0.25), (0.6, h - 0.5, 0.25), (0.6, h - 7.5, -0.25), (0.6, h - 7.5, 0.25), (12.0, h - 4.0, -0.25), (12.0, h - 4.0, 0.25)])
    return union(pole, tri, revolve([(1.6, 0), (1.6, PL)], seg=12))


def sign_round(n, h):
    r = n * P / 2
    disc = transform(revolve([(r, -0.5), (r, 0.5)], seg=SEG), [[1, 0, 0], [0, 0, 1], [0, 1, 0]], (0, h, 0))
    return union(strut((0, 0, 0), (0, h, 0), 0.7, 8), disc, revolve([(1.6, 0), (1.6, PL)], seg=12))


def sign_square(w, hh, h):
    a, c = w * P / 2, hh * P / 2
    return union(strut((0, 0, 0), (0, h, 0), 0.7, 8), box(-a, a, h - c, h + c, -0.5, 0.5), revolve([(1.6, 0), (1.6, PL)], seg=12))


def tree(n, h, conifer=True):
    r = n * P / 2
    trunk = revolve([(r * 0.18, 0), (r * 0.14, h * 0.35)], seg=10)
    if conifer:
        tiers = [revolve([(r * (1.0 - 0.25 * k), h * (0.25 + 0.22 * k)), (0.0, h * (0.25 + 0.22 * k) + h * 0.35)], seg=12) for k in range(3)]
        return union(trunk, *tiers)
    crown = revolve([(0.0, h * 0.3), (r * 0.8, h * 0.4), (r, h * 0.6), (r * 0.8, h * 0.85), (0.0, h)], seg=14)
    return union(trunk, crown)


def palm(h):
    trunk = [strut((0.0, y, 0.6 * math.sin(y / h * 2.0)), (0.0, y + h / 6, 0.6 * math.sin((y + h / 6) / h * 2.0)), 1.4 - 0.5 * y / h, 8) for y in np.linspace(0, h * 5 / 6, 6)]
    leaves = []
    for k in range(6):
        ang = k * math.pi / 3
        dx, dz = math.cos(ang), math.sin(ang)
        leaves.append(hull([(0, h, 0), (0, h + 0.6, 0), (dx * 14 - dz * 2.4, h - 4, dz * 14 + dx * 2.4), (dx * 14 + dz * 2.4, h - 4, dz * 14 - dx * 2.4), (dx * 18, h - 8, dz * 18)]))
    return union(*trunk, *leaves)


def bush(n):
    r = n * P / 2
    rng = np.random.default_rng(n * 7)
    parts = []
    for k in range(5):
        cx, cz = rng.uniform(-r * 0.4, r * 0.4), rng.uniform(-r * 0.4, r * 0.4)
        rr = r * rng.uniform(0.45, 0.65)
        parts.append(revolve([(0.0, 0.0), (rr, rr * 0.6), (rr * 0.8, rr * 1.3), (0.0, rr * 1.6)], seg=10, cx=cx, cz=cz))
    return union(*parts)


def pin(n=2):
    L = n * P * 0.5
    return transform(revolve([(2.4, -L), (2.4, -0.4), (3.0, -0.4), (3.0, 0.4), (2.4, 0.4), (2.4, L)], seg=12), ROT_Y_TO_FRONT, (0, 3.0, 0))


def axle_joiner():
    return transform(revolve([(3.4, -P), (3.4, P)], seg=12), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, 3.4, 0))


def bush_part():
    return transform(revolve([(3.6, 0), (3.6, 1.2), (2.8, 1.6), (2.8, 3.6)], seg=12), ROT_Y_TO_FRONT, (0, 3.6, 0))


def connector_perp():
    a = transform(revolve([(3.4, -P / 2), (3.4, P / 2)], seg=12), [[0, 1, 0], [1, 0, 0], [0, 0, 1]], (0, 3.4, 0))
    b = transform(revolve([(3.4, 0), (3.4, P)], seg=12), ROT_Y_TO_FRONT, (0, 3.4, -3.0))
    return union(a, b)


def ball_joint():
    ball = revolve([(0.0, 3.0), (2.2, 3.6), (3.0, 5.2), (2.2, 6.8), (0.0, 7.4)], seg=14)
    return union(box(-P / 2, P / 2, 0, PL, -P / 2, P / 2), revolve([(1.4, PL), (1.4, 3.6)], seg=10), ball)


CATS = [
    # Kennung, Gruppe (Anzeige)
    ("St", "Steine"), ("Ho", "Hohe Steine"), ("Pl", "Platten"), ("Gr", "Grundplatten"), ("Sc", "Schraegen"), ("Si", "Steile Schraegen"),
    ("Um", "Umgekehrte Schraegen"), ("Fi", "Firste und Ecken"), ("Gb", "Gebogene Schraegen"), ("Ke", "Keile"), ("Bo", "Boegen"),
    ("Ru", "Runde Teile"), ("Ko", "Kegel und Kuppeln"), ("Pa", "Paneele"), ("Fe", "Fenster und Tueren"), ("Za", "Zaeune und Gitter"),
    ("Sa", "Saeulen und Stangen"), ("Te", "Technik-Balken"), ("Wi", "Winkel und Ecken"), ("Ra", "Raeder"), ("Sp", "Spezialteile"),
    # (10.12.) weitere Familien
    ("Fl", "Fliesen"), ("Tr", "Traeger und Kraene"), ("Be", "Behaelter"), ("Fs", "Felsen"), ("Le", "Leitern und Treppen"),
    ("Sh", "Scharniere"), ("Ws", "Windschutzscheiben"), ("Fz", "Fahrzeugteile"), ("Fg", "Fluegel"), ("Ma", "Mauer- und Profilsteine"),
    ("Fa", "Fahnen und Schilder"), ("Pf", "Pflanzen"), ("Tv", "Technik-Verbinder"),
]
ITEMS = []


def add(cat, name, mesh, slug):
    ITEMS.append((cat, name, mesh, slug))


def catalog():
    for w, d in [(1, 1), (1, 2), (1, 3), (1, 4), (1, 6), (1, 8), (1, 10), (1, 12), (1, 16), (2, 2), (2, 3), (2, 4), (2, 6), (2, 8), (2, 10),
                 (4, 4), (4, 6), (4, 10), (4, 12), (8, 8)]:
        add("St", "Stein %dx%d" % (w, d), brick(d, w, H), "st%dx%d" % (w, d))
    for w, d, hh in [(1, 1, 3), (1, 1, 5), (1, 2, 2), (1, 2, 3), (1, 2, 5), (1, 4, 3), (1, 6, 5), (2, 2, 3), (2, 2, 6), (1, 1, 2)]:
        add("Ho", "Stein %dx%dx%d" % (w, d, hh), brick(d, w, hh * H), "ho%dx%dx%d" % (w, d, hh))
    for w, d in [(1, 1), (1, 2), (1, 3), (1, 4), (1, 6), (1, 8), (1, 10), (1, 12), (2, 2), (2, 3), (2, 4), (2, 6), (2, 8), (2, 10), (2, 12),
                 (2, 16), (3, 3), (4, 4), (4, 6), (4, 8), (4, 10), (4, 12), (6, 6), (6, 8), (6, 10), (6, 12), (6, 16), (8, 8), (8, 16), (16, 16)]:
        add("Pl", "Platte %dx%d" % (w, d), brick(d, w, PL), "pl%dx%d" % (w, d))
    for w, d in [(16, 32), (32, 32), (48, 48)]:
        add("Gr", "Grundplatte %dx%d" % (w, d), brick(d, w, 1.2), "gr%dx%d" % (w, d))
    for w in (1, 2, 3, 4, 6, 8):
        add("Sc", "Schräge 45 %dx2" % w, slope(w, 2, H), "sc45_%dx2" % w)
    for w in (1, 2, 3, 4):
        add("Sc", "Schräge 33 %dx3" % w, slope(w, 3, H), "sc33_%dx3" % w)
    for w in (1, 2, 4):
        add("Sc", "Schräge 18 %dx4" % w, slope(w, 4, H), "sc18_%dx4" % w)
    for w, d in [(1, 1), (1, 2), (2, 2)]:
        add("Sc", "Flachschräge %dx%d" % (w, d), cheese(w, d), "scfl_%dx%d" % (w, d))
    for w, h, ang in [(1, 2, 65), (2, 2, 65), (1, 3, 75), (2, 3, 75), (4, 3, 75), (1, 4, 75)]:
        add("Si", "Schräge %d %dx2x%d" % (ang, w, h), slope(w, 2, h * H, lip=1.6), "si%d_%dx2x%d" % (ang, w, h))
    for w in (1, 2, 3, 4):
        add("Um", "Umgekehrte Schräge 45 %dx2" % w, slope(w, 2, H, inverted=True), "um45_%dx2" % w)
    for w in (1, 2, 3):
        add("Um", "Umgekehrte Schräge 33 %dx3" % w, slope(w, 3, H, inverted=True), "um33_%dx3" % w)
    add("Um", "Umgekehrte Schräge 75 1x2x3", slope(1, 2, 3 * H, inverted=True), "um75_1x2x3")
    add("Um", "Umgekehrte Schräge 75 2x2x3", slope(2, 2, 3 * H, inverted=True), "um75_2x2x3")
    for w in (1, 2, 4):
        add("Fi", "First 45 %dx2" % w, ridge(w, 2, H), "fi45_%dx2" % w)
    add("Fi", "First 33 1x3", ridge(1, 3, H, flat=0), "fi33_1x3")
    add("Fi", "First 33 2x3", ridge(2, 3, H, flat=0), "fi33_2x3")
    add("Fi", "Außenecke 45 2x2", corner_convex(2, H), "fiae45_2x2")
    add("Fi", "Außenecke 33 3x3", corner_convex(3, H), "fiae33_3x3")
    add("Fi", "Innenecke 45 3x3", corner_concave(3, H), "fiie45_3x3")
    add("Fi", "Innenecke 33 4x4", corner_concave(4, H), "fiie33_4x4")
    add("Fi", "Spitze 45 2x2", pyramid(2, H), "fisp45_2x2")
    add("Fi", "Pyramide 4x4", pyramid(4, 2 * H), "fipy_4x4")
    for w, d in [(1, 2), (2, 2), (1, 3), (2, 3), (1, 4), (2, 4), (1, 6), (2, 6)]:
        add("Gb", "Gebogen %dx%d" % (w, d), curved(w, d, H, top=0), "gb%dx%d" % (w, d))
    for w, d in [(1, 4), (1, 6), (1, 8), (2, 6)]:
        add("Gb", "Bogendach %dx%d" % (w, d), curved(w, d, H, double=True), "gbd%dx%d" % (w, d))
    for w, d in [(1, 2), (2, 2)]:
        add("Gb", "Gebogen umgekehrt %dx%d" % (w, d), curved(w, d, H, inverted=True), "gbu%dx%d" % (w, d))
    for w, d, s in [(2, 3, 'L'), (2, 3, 'R'), (2, 4, 'L'), (2, 4, 'R'), (3, 6, 'L'), (3, 6, 'R'), (4, 8, 'L'), (4, 8, 'R'), (6, 12, 'L'), (6, 12, 'R')]:
        add("Ke", "Keilplatte %dx%d %s" % (w, d, "links" if s == 'L' else "rechts"), wedge_plate(w, d, PL, s), "kep%dx%d%s" % (w, d, s.lower()))
    for w, d in [(2, 4), (4, 4), (3, 6), (4, 8)]:
        add("Ke", "Spitzkeil %dx%d" % (w, d), wedge_plate(w, d, PL, 'C'), "kesp%dx%d" % (w, d))
    for n in (2, 3, 4):
        add("Ke", "Platte Ecke ab %dx%d" % (n, n), wedge_corner(n, PL), "keec%d" % n)
    for w, d, s in [(2, 3, 'L'), (2, 3, 'R'), (2, 4, 'L'), (2, 4, 'R'), (3, 8, 'L'), (3, 8, 'R')]:
        add("Ke", "Keilstein %dx%d %s" % (w, d, "links" if s == 'L' else "rechts"), wedge_plate(w, d, H, s), "kes%dx%d%s" % (w, d, s.lower()))
    for w, hh, top in [(3, 1, PL), (4, 1, PL), (4, 2, PL), (6, 1, PL), (6, 2, PL), (6, 3, H), (8, 2, PL), (12, 3, PL)]:
        add("Bo", "Bogen 1x%dx%d" % (w, hh), arch(w, hh * H, top=top), "bo1x%dx%d" % (w, hh))
    add("Bo", "Spitzbogen 1x6x2", arch(6, 2 * H, curve=False), "bosp1x6x2")
    add("Bo", "Bogen 1x5x4", arch(5, 4 * H), "bo1x5x4")
    for n in (1, 2, 4, 6):
        add("Ru", "Rundplatte %dx%d" % (n, n), round_plate(n, PL), "rupl%d" % n)
    for n in (1, 2, 4):
        add("Ru", "Rundstein %dx%d" % (n, n), round_plate(n, H), "rust%d" % n)
    for n in (1, 2, 3, 4):
        add("Ru", "Viertelkreis-Platte %dx%d" % (n, n), quarter(n, PL), "ruvp%d" % n)
    for n in (2, 3, 4, 6):
        add("Ru", "Viertelkreis-Stein %dx%d" % (n, n), quarter(n, H), "ruvs%d" % n)
    for n in (2, 3):
        add("Ru", "Bogenplatte %dx%d" % (n, n), macaroni(n, PL), "rubp%d" % n)
    for n in (2, 3, 4, 6):
        add("Ru", "Bogenstein %dx%d" % (n, n), macaroni(n, H), "rubs%d" % n)
    add("Ru", "Halbrundstein 1x2", revolve([(P, 0), (P, H)], 0, math.pi, SEG, 0, 0), "ruhb1x2")
    add("Ru", "Zylinder 2x2x2", round_plate(2, 2 * H), "ruzy2x2")
    add("Ru", "Zylinder 4x4x4", round_plate(4, 4 * H), "ruzy4x4")
    for n, h in [(1, H), (2, 2 * H), (3, 2 * H), (4, 2 * H)]:
        add("Ko", "Kegel %dx%d" % (n, n), cone(n, h, top=P * 0.3 if n > 1 else 1.2), "kok%d" % n)
    add("Ko", "Spitzkegel 2x2x2", cone(2, 2 * H), "koks2")
    for n in (2, 4, 6):
        add("Ko", "Kuppel %dx%d" % (n, n), dome(n), "kokp%d" % n)
    for n in (2, 4, 6, 8):
        add("Ko", "Schale %dx%d" % (n, n), dish(n), "kosh%d" % n)
    for w, h in [(2, 1), (2, 2), (2, 3), (4, 1), (4, 3), (6, 5)]:
        add("Pa", "Paneel 1x%dx%d" % (w, h), panel(w, h * H), "pa1x%dx%d" % (w, h))
    add("Pa", "Eckpaneel 1x1x1", panel_corner(1, H), "paec1")
    add("Pa", "Eckpaneel 2x2x1", panel_corner(2, H), "paec2")
    add("Pa", "Eckpaneel 3x3x6", panel_corner(3, 6 * H), "paec3")
    for w, h in [(2, 2), (2, 3), (3, 3), (4, 2), (4, 3), (4, 5), (6, 6)]:
        add("Fe", "Fensterrahmen 1x%dx%d" % (w, h), frame(w, h * H), "fefr1x%dx%d" % (w, h))
    add("Fe", "Türrahmen 1x4x6", frame(4, 6 * H, bottom=0), "fetu1x4x6")
    add("Fe", "Türrahmen 1x4x5", frame(4, 5 * H, bottom=0), "fetu1x4x5")
    add("Fe", "Torrahmen 1x8x6", frame(8, 6 * H, bottom=0, side=P), "feto1x8x6")
    for w, h in [(4, 1), (4, 2), (6, 2)]:
        add("Za", "Zaun 1x%dx%d" % (w, h), fence(w, h * H), "zaza1x%dx%d" % (w, h))
    for w, h in [(4, 2), (4, 3), (6, 4)]:
        add("Za", "Gitter 1x%dx%d" % (w, h), lattice(w, h * H), "zagi1x%dx%d" % (w, h))
    for w, d in [(1, 2), (2, 2)]:
        add("Za", "Lüftungsgitter %dx%d" % (w, d), grille(d, w), "zalu%dx%d" % (w, d))
    for n in (3, 4, 6, 8, 12):
        add("Sa", "Stange %d" % n, bar(n), "sast%d" % n)
    for h in (3, 6, 10):
        add("Sa", "Säule 2x2x%d" % h, column(2, h * H), "sasa2x%d" % h)
    add("Sa", "Säule 1x1x6", column(1, 6 * H), "sasa1x6")
    add("Sa", "Antenne 1x1x4", antenna(4 * H), "saan4")
    add("Sa", "Antenne 1x1x8", antenna(8 * H), "saan8")
    for n in (3, 5, 7, 9, 11, 13, 15):
        add("Te", "Lochbalken %d" % n, liftarm(n), "teba%d" % n)
    for n in (3, 5, 7):
        add("Te", "Lochbalken flach %d" % n, liftarm(n, thick=False), "tebf%d" % n)
    add("Te", "Winkelbalken 2x4", liftarm_l(2, 4), "tewb2x4")
    add("Te", "Winkelbalken 3x5", liftarm_l(3, 5), "tewb3x5")
    for n in (2, 3, 4, 6, 8, 10, 12):
        add("Te", "Achse %d" % n, axle(n), "teac%d" % n)
    add("Wi", "Winkel 1x2 - 1x2", bracket(2, 1, 2, 1), "wiwi1212")
    add("Wi", "Winkel 1x2 - 2x2", bracket(2, 1, 2, 2), "wiwi1222")
    add("Wi", "Winkel 1x2 - 1x4", bracket(2, 1, 4, 1), "wiwi1214")
    add("Wi", "Winkel 2x2 - 2x2", bracket(2, 2, 2, 2), "wiwi2222")
    add("Wi", "Winkel 1x4 - 1x4", bracket(4, 1, 4, 1), "wiwi1414")
    add("Wi", "Eckplatte 2x2", corner_l(2, PL), "wiep2")
    add("Wi", "Eckplatte 4x4", corner_l(4, PL), "wiep4")
    add("Wi", "Eckplatte 6x6", corner_l(6, PL), "wiep6")
    add("Wi", "Eckstein 2x2", corner_l(2, H), "wies2")
    add("Wi", "Eckstein 4x4", corner_l(4, H), "wies4")
    for rad, wd, name in [(1.0, 1.0, "klein"), (1.6, 1.5, "mittel"), (2.4, 2.0, "groß"), (3.4, 2.5, "sehr groß"), (5.0, 3.0, "Traktor")]:
        add("Ra", "Rad %s" % name, tyre(rad, wd), "rara_%d" % int(rad * 10))
    for t in (8, 16, 24, 40):
        add("Ra", "Zahnrad %d Zähne" % t, gear(t), "razr%d" % t)
    add("Ra", "Drehkranz 4x4", turntable(4), "radk4")
    add("Ra", "Drehkranz 6x6", turntable(6), "radk6")
    # Spezialteile (Nutzer 06.12. 18:47)
    add("Sp", "Überrollkäfig 4x4", roll_cage(4, 4, 3 * H), "spuk4x4")
    add("Sp", "Überrollkäfig 4x6", roll_cage(4, 6, 3 * H), "spuk4x6")
    add("Sp", "Überrollkäfig 6x6", roll_cage(6, 6, 4 * H), "spuk6x6")
    add("Sp", "Überrollbügel 4x2", roll_cage(4, 2, 2 * H, arch=False), "spub4x2")
    for n in (4, 6, 8):
        add("Sp", "Satellitenschüssel %dx%d" % (n, n), sat_dish(n), "spsat%d" % n)
    add("Sp", "Radarschüssel 10x10", sat_dish(10, stand=False), "spsat10")
    for rb, L, name in [(1.0 * P, 3 * H, "2x2"), (1.5 * P, 4 * H, "3x3"), (2.0 * P, 6 * H, "4x4")]:
        add("Sp", "Bohrkopf %s" % name, drill(rb, L), "spbk%s" % name.replace("x", "_"))
    for n in (4, 8, 12):
        add("Sp", "Wellschlauch %d" % n, hose(n), "spws%d" % n)
    add("Sp", "Rohr 8", hose(8, ribs=False), "sprr8")
    add("Sp", "Scheinwerfer 1x1", headlight(), "spsw1")
    add("Sp", "Auspuff 1x1x3", exhaust(3 * H), "spap3")
    add("Sp", "Auspuff 1x1x5", exhaust(5 * H), "spap5")
    add("Sp", "Cockpit-Haube 4x4", canopy(4, 4, 2 * H), "spch4x4")
    add("Sp", "Cockpit-Haube 4x6", canopy(4, 6, 2 * H), "spch4x6")
    add("Sp", "Cockpit-Haube 6x8", canopy(6, 8, 3 * H), "spch6x8")
    add("Sp", "Propeller 6", propeller(6), "sppr6")
    add("Sp", "Propeller 10", propeller(10), "sppr10")

    # (10.12.) weitere Familien nach rebrickable/bricklink
    for w, d in [(1, 1), (1, 2), (1, 3), (1, 4), (1, 6), (1, 8), (2, 2), (2, 3), (2, 4), (2, 6), (3, 6), (4, 4), (6, 6), (8, 16)]:
        add("Fl", "Fliese %dx%d" % (w, d), tile(w, d), "fl%dx%d" % (w, d))
    for n in (1, 2, 3, 4):
        add("Fl", "Fliese rund %dx%d" % (n, n), round_plate(n, PL), "flr%d" % n)
    for n in (1, 2, 3, 4):
        add("Fl", "Fliese Viertelkreis %dx%d" % (n, n), quarter(n, PL), "flq%d" % n)
    for n in (2, 3, 4):
        add("Fl", "Fliese Bogen %dx%d" % (n, n), macaroni(n, PL), "flb%d" % n)
    for w, d in [(1, 2), (1, 4), (2, 2)]:
        add("Fl", "Fliese mit Gitter %dx%d" % (w, d), grille(d, w), "flg%dx%d" % (w, d))
    for w, h in [(4, 1), (6, 1), (8, 1), (12, 2), (16, 2), (8, 4)]:
        add("Tr", "Gittertraeger 1x%dx%d" % (w, h), girder(w, h * H), "trg1x%dx%d" % (w, h))
    for w, h in [(6, 2), (10, 3)]:
        add("Tr", "Gittertraeger 2x%dx%d" % (w, h), girder(w, h * H, d=2), "trg2x%dx%d" % (w, h))
    for h in (6, 10, 16, 24):
        add("Tr", "Stuetze 2x2x%d" % h, support_tri(h * H), "trst%d" % h)
    for n in (8, 12, 16, 24):
        add("Tr", "Kranausleger 2x%d" % n, crane_arm(n), "trka%d" % n)
    add("Tr", "Kranhaken", hook(), "trkh")
    add("Tr", "Seilwinde 1x4", winch(4), "trsw4")
    add("Tr", "Seilwinde 1x6", winch(6), "trsw6")
    for w, d, hh in [(2, 2, 2), (3, 3, 2), (4, 4, 3), (2, 4, 2), (4, 6, 4)]:
        add("Be", "Kiste %dx%dx%d" % (w, d, hh), crate(w, d, hh * H), "bek%dx%dx%d" % (w, d, hh))
    for n, hh in [(2, 2), (2, 3), (3, 4), (4, 4)]:
        add("Be", "Fass %dx%dx%d" % (n, n, hh), barrel(n, hh * H), "bef%dx%d" % (n, hh))
    for w, d in [(2, 2), (2, 4), (4, 6)]:
        add("Be", "Truhe %dx%d" % (w, d), chest(w, d), "bet%dx%d" % (w, d))
    for w, d, hh in [(2, 2, 3), (2, 3, 3), (4, 2, 5)]:
        add("Be", "Schrank %dx%dx%d" % (w, d, hh), cupboard(w, d, hh * H), "bes%dx%dx%d" % (w, d, hh))
    for n in (2, 3, 4):
        add("Be", "Eimer %dx%d" % (n, n), bucket(n), "bee%d" % n)
    for n, L in [(2, 4), (4, 8), (6, 12)]:
        add("Be", "Tank %dx%d" % (n, L), tank(n, L * P), "betk%dx%d" % (n, L))
    for i, (w, d, hh) in enumerate([(1, 2, 1), (2, 2, 1), (2, 2, 2), (2, 4, 2), (3, 4, 2), (4, 4, 3), (4, 6, 4), (6, 6, 5), (8, 8, 6), (10, 10, 8)]):
        add("Fs", "Felsbrocken %dx%dx%d" % (w, d, hh), rock(w, d, hh * H, 100 + i), "fsb%dx%dx%d" % (w, d, hh))
    for i, (w, hh) in enumerate([(4, 4), (6, 6), (8, 6), (10, 8), (16, 10)]):
        add("Fs", "Felswand %dx%d" % (w, hh), rock_wall(w, hh * H, 200 + i), "fsw%dx%d" % (w, hh))
    for hh in (3, 6, 10, 16):
        add("Le", "Leiter 2x%d" % hh, ladder(hh * H), "lel%d" % hh)
    for w, d, hh in [(2, 4, 3), (4, 4, 3), (2, 6, 6), (4, 8, 6)]:
        add("Le", "Treppe %dx%dx%d" % (w, d, hh), stairs(w, d, hh * H), "letr%dx%dx%d" % (w, d, hh))
    for w in (4, 6, 8):
        add("Le", "Gelaender 1x%d" % w, handrail(w, 2 * H), "lege%d" % w)
    for w, d in [(1, 2), (1, 4), (2, 2), (2, 4), (4, 4)]:
        add("Sh", "Scharnierplatte %dx%d" % (w, d), hinge_plate(w, d), "shp%dx%d" % (w, d))
    for w in (2, 4):
        add("Sh", "Scharnierstein 1x%d" % w, hinge_brick(w), "shs%d" % w)
    for w, d, hh, cv in [(2, 4, 2, False), (4, 4, 2, False), (4, 3, 1, False), (6, 4, 2, False), (6, 6, 3, False), (4, 4, 2, True), (6, 4, 2, True), (8, 6, 3, True)]:
        add("Ws", "Windschutzscheibe %dx%dx%d%s" % (w, d, hh, " gewoelbt" if cv else ""), windscreen(w, d, hh * H, cv), "ws%dx%dx%d%s" % (w, d, hh, "g" if cv else ""))
    for w, d in [(2, 4), (2, 6), (4, 4)]:
        add("Fz", "Kotfluegel %dx%d" % (w, d), mudguard(w, d), "fzkf%dx%d" % (w, d))
    for w, d in [(4, 10), (6, 12), (6, 16)]:
        add("Fz", "Fahrgestell %dx%d" % (w, d), vehicle_base(w, d), "fzfg%dx%d" % (w, d))
    for w, d, hh in [(6, 8, 2), (8, 12, 3), (10, 16, 4)]:
        add("Fz", "Bootsbug %dx%dx%d" % (w, d, hh), boat_bow(w, d, hh * H), "fzbb%dx%dx%d" % (w, d, hh))
    for w in (2, 4, 6):
        add("Fz", "Stossstange 1x%d" % w, bumper(w), "fzss%d" % w)
    for w, d, sd in [(3, 8, 'L'), (3, 8, 'R'), (4, 9, 'L'), (4, 9, 'R'), (6, 12, 'L'), (6, 12, 'R'), (8, 16, 'L'), (8, 16, 'R')]:
        add("Fg", "Fluegelplatte %dx%d %s" % (w, d, "links" if sd == 'L' else "rechts"), wing(w, d, sd), "fgp%dx%d%s" % (w, d, sd.lower()))
    for d, hh in [(4, 3), (6, 4), (8, 6)]:
        add("Fg", "Leitwerk 1x%dx%d" % (d, hh), fin(d, hh * H), "fglw%dx%d" % (d, hh))
    for w, hh in [(1, 1), (2, 1), (4, 1), (2, 2), (4, 3)]:
        add("Ma", "Palisadenstein 1x%dx%d" % (w, hh), log_brick(w, hh), "map1x%dx%d" % (w, hh))
    for w, hh in [(2, 1), (4, 1), (6, 1), (4, 2), (2, 3)]:
        add("Ma", "Mauerstein 1x%dx%d" % (w, hh), masonry(w, hh), "mam1x%dx%d" % (w, hh))
    for w in (3, 4, 6):
        add("Ma", "Stein mit Bogen 1x%d" % w, bow_brick(w), "mab1x%d" % w)
    for w, h in [(2, 4), (3, 6), (4, 8)]:
        add("Fa", "Fahne %dx%d" % (w, h), flag(w, h * H), "faf%dx%d" % (w, h))
    add("Fa", "Wimpel 1x6", pennant(6 * H), "faw6")
    for n in (2, 3, 4):
        add("Fa", "Schild rund %dx%d" % (n, n), sign_round(n, 4 * H), "fasr%d" % n)
    for w, hh in [(2, 2), (4, 2), (6, 3)]:
        add("Fa", "Schild %dx%d" % (w, hh), sign_square(w, hh, 4 * H), "fass%dx%d" % (w, hh))
    for n, hh, con in [(2, 4, True), (4, 8, True), (6, 12, True), (3, 5, False), (6, 10, False)]:
        add("Pf", "%s %dx%dx%d" % ("Nadelbaum" if con else "Laubbaum", n, n, hh), tree(n, hh * H, con), "pf%s%dx%d" % ("n" if con else "l", n, hh))
    add("Pf", "Palme 1x1x10", palm(10 * H), "pfpa10")
    for n in (2, 3, 4):
        add("Pf", "Busch %dx%d" % (n, n), bush(n), "pfb%d" % n)
    for n in (2, 3):
        add("Tv", "Steckverbinder %d" % n, pin(n), "tvp%d" % n)
    add("Tv", "Achsverbinder 2", axle_joiner(), "tvaj2")
    add("Tv", "Buchse", bush_part(), "tvbu")
    add("Tv", "Querverbinder", connector_perp(), "tvqv")
    add("Tv", "Kugelgelenk 1x1", ball_joint(), "tvkg")


# ---------------------------------------------------------------- Ausgabe
def write_pie(path, m):
    L = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 256 256" % TEX, "NORMALMAP 0 page-2920-modbricks_nm.png", "SPECULARMAP 0 page-2920-modbricks_spec.png",
         "LEVELS 1", "LEVEL 1", "POINTS %d" % len(m.P)]
    L += ["\t%.3f %.3f %.3f" % p for p in m.P]
    L.append("NORMALS %d" % len(m.T))   # vor POLYGONS (je Dreieck drei Eckennormalen)
    for _, _, _, _, ns in m.T:
        L.append("\t" + " ".join("%.4f %.4f %.4f" % tuple(n) for n in ns))
    L.append("POLYGONS %d" % len(m.T))
    for a, b, c, uv, _ in m.T:
        L.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.4f %.4f" % (u, 1 - v) for u, v in uv)))
    L.append("CONNECTORS 1")
    top = max(p[1] for p in m.P) if m.P else 0
    L.append("\t0 0 %d" % int(round(top)))
    with open(path, "w", encoding="latin-1", newline="\n") as fh:
        fh.write("\n".join(L) + "\n")


def main():
    textures()
    catalog()
    os.makedirs(BODY_DIR, exist_ok=True)
    for f in os.listdir(BODY_DIR):
        if f.startswith("modbrick_"):
            os.remove(os.path.join(BODY_DIR, f))   # alter Katalog (eigene Ausgabe dieses Skripts)
    B = {}
    for cat, name, mesh, slug in ITEMS:
        model = "modbrick_%s.pie" % slug
        write_pie(os.path.join(BODY_DIR, model), mesh)
        bid = "ModBrick%s_%s" % (cat, slug)
        assert bid not in B, bid
        xs = [p[0] for p in mesh.P]; zs = [p[2] for p in mesh.P]; ys = [p[1] for p in mesh.P]
        vol = max(1.0, (max(xs) - min(xs)) * (max(zs) - min(zs)) * (max(ys) - min(ys)) / 600.0)
        B[bid] = {"modInherit": "Body1REC", "id": bid, "name": name, "model": model, "designable": 0, "size": "LIGHT",
                  "hitpoints": int(10 + vol * 4), "armourKinetic": 4, "armourHeat": 4, "weight": int(5 + vol * 3), "powerOutput": 0,
                  "buildPower": int(2 + vol), "buildPoints": int(10 + vol * 4), "weaponSlots": 0, "modBrickGroup": dict(CATS)[cat]}
    d = os.path.join(ROOT, "data/base/diffs/bricks/stats")
    os.makedirs(d, exist_ok=True)
    json.dump(B, open(os.path.join(d, "body.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print("Bausteine:", len(ITEMS))


main()
