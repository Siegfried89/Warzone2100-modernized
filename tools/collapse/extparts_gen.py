#!/usr/bin/env python3
# Anbauteile und Kosmetik fuer die Turm-Plaetze im Designer (Collapse Protocol, Wunsch 01.12. 19:08 E11):
#   Anbauteile: Truppenabteil (WW2-Halbketten/BTR-Aufbau mit schraegen Seitenplatten, 4 Mann), Reaktivpanzerung, Ersatzteiltraeger
#   Kosmetik:   Kriegsstandarte des Kollektivs, Banner des Projekts, Nexus-Statue, Fluegel, Stacheln, Antennen
# AAA-Vorgaben des Nutzers (07.12. 00:04/00:47): echte Geometrie, sparsam bei Kleinteilen (Feinheiten in der Normalenkarte), weiche
# Normalen (Fasen mit gebogenen Normalen statt harter Kanten), eigene Farb-/Normalen-/Glanzkarten mit hoher Texeldichte, getrennte
# Materialien, eingebackene Umgebungsverdeckung (AO, Strahlen gegen das eigene Modell und das Fahrzeugdach), Glanzlichter an kleinen
# Stellen (Nieten, Bolzen, abgewetzte Kanten), Spielerfarbe ueber die TC-Maske, Leuchtkarte (Nexus-Gravuren, Antennen-LED).
# Alles eigene Inhalte (keine Fremdassets), Embleme frei entworfen.
# Ausgabe: data/base/components/weapons/modext*.pie, data/base/modtex/page-2924-modext{,_nm,_spec,_glow}.png, page-2924_tcmask.png
import math, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
PAGE = 'page-2924-modext'
ATLAS = 2048                 # (07.12.) hohe Texeldichte: 7-20 Texel je Einheit (WZ-Originale etwa 2)
GRID = 3                     # 3x3 Zellen, je Teil eine
CELL = ATLAS // GRID
PAD = 8                      # Abstand zwischen den Inseln (Mip-Stufen bluten nicht hinueber)


# ---------------------------------------------------------------------------------------------------------------------------------
# Geometrie: Teile bestehen aus Inseln (Charts) - jede Insel hat ein Material und eigene 2D-Koordinaten in Modell-Einheiten
# ---------------------------------------------------------------------------------------------------------------------------------
def nrm(v):
    v = np.asarray(v, dtype=float)
    l = np.linalg.norm(v)
    return v / l if l > 1e-12 else v


class Chart:
    def __init__(self, mat, flags=()):
        self.mat = mat
        self.flags = set(flags)
        self.tris = []        # [(p, n, uv)] * 3 ; uv = Insel-Koordinaten in Einheiten

    def tri(self, a, b, c):
        self.tris.append((a, b, c))


class Part:
    def __init__(self, name):
        self.name = name
        self.charts = []

    def chart(self, mat, flags=()):
        c = Chart(mat, flags)
        self.charts.append(c)
        return c


def M_id():
    return np.eye(4)


def M_t(x, y, z):
    m = np.eye(4); m[:3, 3] = (x, y, z); return m


def M_rx(a):
    c, s = math.cos(a), math.sin(a); m = np.eye(4); m[1, 1] = c; m[1, 2] = -s; m[2, 1] = s; m[2, 2] = c; return m


def M_ry(a):
    c, s = math.cos(a), math.sin(a); m = np.eye(4); m[0, 0] = c; m[0, 2] = s; m[2, 0] = -s; m[2, 2] = c; return m


def M_rz(a):
    c, s = math.cos(a), math.sin(a); m = np.eye(4); m[0, 0] = c; m[0, 1] = -s; m[1, 0] = s; m[1, 1] = c; return m


def M_s(x, y, z):
    m = np.eye(4); m[0, 0] = x; m[1, 1] = y; m[2, 2] = z; return m


def mul(*ms):
    r = np.eye(4)
    for m in ms:
        r = r @ m
    return r


def tp(M, p):
    return (M @ np.array([p[0], p[1], p[2], 1.0]))[:3]


def tn(M, n):
    return nrm(np.linalg.inv(M[:3, :3]).T @ np.asarray(n, dtype=float))


def add_tri(ch, M, pts, nrms, uvs):
    """Dreieck in Modell-Koordinaten (CCW von aussen = Vorderseite)"""
    v = [(tp(M, pts[i]), tn(M, nrms[i]), (float(uvs[i][0]), float(uvs[i][1]))) for i in range(3)]
    # Umlauf an der Normalen ausrichten (Spiegelungen in M drehen ihn um)
    fn = np.cross(v[1][0] - v[0][0], v[2][0] - v[0][0])
    if np.dot(fn, v[0][1] + v[1][1] + v[2][1]) < 0:
        v = [v[0], v[2], v[1]]
    ch.tri(*v)


def poly2d_tris(poly):
    """Ohrenschneiden fuer ein einfaches Polygon (2D, beliebiger Umlauf) -> Indextripel CCW"""
    pts = [np.asarray(p, dtype=float) for p in poly]
    area = sum(pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1] for i in range(len(pts)))
    idx = list(range(len(pts)))
    if area < 0:
        idx.reverse()
    out = []
    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    guard = 0
    while len(idx) > 3 and guard < 1000:
        guard += 1
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = pts[i0], pts[i1], pts[i2]
            if cross(a, b, c) <= 1e-9:
                continue
            ok = True
            for j in idx:
                if j in (i0, i1, i2):
                    continue
                p = pts[j]
                if cross(a, b, p) >= -1e-9 and cross(b, c, p) >= -1e-9 and cross(c, a, p) >= -1e-9:
                    ok = False; break
            if ok:
                out.append((i0, i1, i2)); idx.pop(k); break
    if len(idx) == 3:
        out.append(tuple(idx))
    return out


def flat_poly(part, mat, pts3, M=None, flags=(), normal=None):
    """ebenes Polygon (Punkte in Reihenfolge, CCW von der Vorderseite), eigene Insel"""
    M = M_id() if M is None else M
    P = [np.asarray(p, dtype=float) for p in pts3]
    n = nrm(normal) if normal is not None else nrm(sum(np.cross(P[i] - P[0], P[i + 1] - P[0]) for i in range(1, len(P) - 1)))
    eu = nrm(P[1] - P[0])
    ev = np.cross(n, eu)
    uv = [(np.dot(p - P[0], eu), np.dot(p - P[0], ev)) for p in P]
    ch = part.chart(mat, flags)
    for i0, i1, i2 in poly2d_tris(uv):
        add_tri(ch, M, [P[i0], P[i1], P[i2]], [n, n, n], [uv[i0], uv[i1], uv[i2]])
    return ch


def cbox(part, mat, size, c, M, edge_mat=None, skip=(), flags=()):
    """Kasten mit Fasen (c) und gebogenen Normalen auf den Fasen: wirkt rund und weich bei 44 Dreiecken.
    skip: Seiten ohne Geometrie ('-y' fuer aufliegende Boeden)"""
    sx, sy, sz = (s / 2.0 for s in size)
    c = min(c, sx * 0.45, sy * 0.45, sz * 0.45)
    em = edge_mat or mat
    ax = [np.array(v, dtype=float) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
    half = (sx, sy, sz)
    def P(sgn):   # sgn: Vorzeichen je Achse, Wert = Abstand von der Flaeche (0 = Flaeche, 1 = eingerueckt)
        return np.array([sgn[i][0] * (half[i] - (c if sgn[i][1] else 0.0)) for i in range(3)])
    faces = []
    for a in range(3):
        for s in (1, -1):
            name = ('+' if s > 0 else '-') + 'xyz'[a]
            if name in skip:
                continue
            b, d = (a + 1) % 3, (a + 2) % 3
            n = ax[a] * s
            def corner(sb, sd):
                p = np.zeros(3); p[a] = s * half[a]; p[b] = sb * (half[b] - c); p[d] = sd * (half[d] - c); return p
            quad = [corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)]
            if s < 0:
                quad.reverse()
            ch = part.chart(mat, flags)
            eu = nrm(quad[1] - quad[0]); ev = np.cross(n, eu)
            uv = [(np.dot(q - quad[0], eu), np.dot(q - quad[0], ev)) for q in quad]
            add_tri(ch, M, [quad[0], quad[1], quad[2]], [n] * 3, [uv[0], uv[1], uv[2]])
            add_tri(ch, M, [quad[0], quad[2], quad[3]], [n] * 3, [uv[0], uv[2], uv[3]])
    if c <= 1e-6:
        return
    # Fasen an den 12 Kanten: Streifen zwischen zwei Flaechen, Normalen wie die angrenzende Flaeche (weich)
    for a in range(3):          # Kante laeuft entlang Achse a
        b, d = (a + 1) % 3, (a + 2) % 3
        for sb in (1, -1):
            for sd in (1, -1):
                nb, nd = ax[b] * sb, ax[d] * sd
                L = half[a] - c
                def pt(t, onb):
                    p = np.zeros(3); p[a] = t
                    if onb:   # auf Flaeche b
                        p[b] = sb * half[b]; p[d] = sd * (half[d] - c)
                    else:
                        p[b] = sb * (half[b] - c); p[d] = sd * half[d]
                    return p
                q = [pt(-L, True), pt(L, True), pt(L, False), pt(-L, False)]
                nn = [nb, nb, nd, nd]
                w = c * math.sqrt(2)
                uvs = [(0, 0), (2 * L, 0), (2 * L, w), (0, w)]
                ch = part.chart(em, set(flags) | {'edge'})
                add_tri(ch, M, [q[0], q[1], q[2]], [nn[0], nn[1], nn[2]], [uvs[0], uvs[1], uvs[2]])
                add_tri(ch, M, [q[0], q[2], q[3]], [nn[0], nn[2], nn[3]], [uvs[0], uvs[2], uvs[3]])
    # Ecken: Dreieck zwischen den drei Flaechen
    for sx_ in (1, -1):
        for sy_ in (1, -1):
            for sz_ in (1, -1):
                s3 = (sx_, sy_, sz_)
                pts, ns = [], []
                for a in range(3):
                    p = np.array([s3[i] * (half[i] - (0 if i == a else c)) for i in range(3)])
                    pts.append(p); ns.append(ax[a] * s3[a])
                w = c * math.sqrt(2)
                ch = part.chart(em, set(flags) | {'edge'})
                add_tri(ch, M, pts, ns, [(0, 0), (w, 0), (w / 2, w * 0.866)])


def lathe(part, mat, prof, sides, M, flags=(), sharp=40.0, u_scale=None, band_mats=None, close_ends=True, facet=False):
    """Drehkoerper um die lokale y-Achse. prof = [(y, r)]; Normalen weich ausser an Knicken > sharp Grad (dort getrennte Insel-Kante).
    Eine Insel je Abschnitt zwischen scharfen Knicken (u = Umfang an der Bezugsstelle, v = Profil-Bogenlaenge)."""
    n = len(prof)
    segs = []
    start = 0
    def dirv(i, j):
        dy, dr = prof[j][0] - prof[i][0], prof[j][1] - prof[i][1]
        l = math.hypot(dy, dr) or 1.0
        return dy / l, dr / l
    for i in range(1, n - 1):
        a = dirv(i - 1, i); b = dirv(i, i + 1)
        ang = math.degrees(math.acos(max(-1.0, min(1.0, a[0] * b[0] + a[1] * b[1]))))
        if ang > sharp:
            segs.append((start, i)); start = i
    segs.append((start, n - 1))
    for si, (i0, i1) in enumerate(segs):
        sub = prof[i0:i1 + 1]
        m = len(sub)
        if m < 2:
            continue
        # Profil-Normalen (2D: radial, axial): rechts der Laufrichtung (y, r) -> (dr... ) so dass vorwaerts nach oben = aussen
        def pn(k):
            a, b = max(0, k - 1), min(m - 1, k + 1)
            dy, dr = sub[b][0] - sub[a][0], sub[b][1] - sub[a][1]
            l = math.hypot(dy, dr) or 1.0
            return (dy / l, -dr / l)     # (radial, axial)
        arc = [0.0]
        for k in range(1, m):
            arc.append(arc[-1] + math.hypot(sub[k][0] - sub[k - 1][0], sub[k][1] - sub[k - 1][1]))
        rref = max(max(r for _, r in sub), 0.05)
        circ = 2 * math.pi * rref if u_scale is None else u_scale
        mt = mat if band_mats is None else band_mats[si % len(band_mats)]
        ch = part.chart(mt, flags)
        for k in range(m - 1):
            (y0, r0), (y1, r1) = sub[k], sub[k + 1]
            if abs(y1 - y0) < 1e-9 and abs(r1 - r0) < 1e-9:
                continue
            n0, n1 = pn(k), pn(k + 1)
            for j in range(sides):
                t0, t1 = 2 * math.pi * j / sides, 2 * math.pi * (j + 1) / sides
                def P(y, r, t):
                    return (r * math.cos(t), y, -r * math.sin(t))
                def N(t, nn):
                    if facet:
                        t = 0.5 * (t0 + t1)
                    return (math.cos(t) * nn[0], nn[1], -math.sin(t) * nn[0])
                u0, u1 = circ * j / sides, circ * (j + 1) / sides
                A = (P(y0, r0, t0), N(t0, n0), (u0, arc[k]))
                B = (P(y0, r0, t1), N(t1, n0), (u1, arc[k]))
                C = (P(y1, r1, t1), N(t1, n1), (u1, arc[k + 1]))
                D = (P(y1, r1, t0), N(t0, n1), (u0, arc[k + 1]))
                if r0 > 1e-6:
                    add_tri(ch, M, [A[0], B[0], C[0]], [A[1], B[1], C[1]], [A[2], B[2], C[2]])
                if r1 > 1e-6:
                    add_tri(ch, M, [A[0], C[0], D[0]], [A[1], C[1], D[1]], [A[2], C[2], D[2]])
    if close_ends:
        for (y, r), up in ((prof[0], False), (prof[-1], True)):
            if r > 1e-6:
                pts = [(r * math.cos(2 * math.pi * j / sides), y, -r * math.sin(2 * math.pi * j / sides)) for j in range(sides)]
                if not up:
                    pts.reverse()
                flat_poly(part, mat if band_mats is None else band_mats[0 if not up else -1], pts, M, flags, normal=(0, 1 if up else -1, 0))


def extrude(part, mat, poly, depth, M, side_mat=None, flags=(), side_flags=('edge',), smooth_sides=False):
    """Polygon in der lokalen xy-Ebene, Dicke entlang z (von -depth/2 bis +depth/2). Seitenband als eine Insel (u = Umfang)."""
    P = [np.array([p[0], p[1]], dtype=float) for p in poly]
    area = sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P)))
    if area < 0:
        P.reverse()
    h = depth / 2.0
    front = [(p[0], p[1], h) for p in P]
    back = [(p[0], p[1], -h) for p in reversed(P)]
    flat_poly(part, mat, front, M, flags, normal=(0, 0, 1))
    flat_poly(part, mat, back, M, flags, normal=(0, 0, -1))
    ch = part.chart(side_mat or mat, set(flags) | set(side_flags))
    nP = len(P)
    seg_n = []
    for i in range(nP):
        a, b = P[i], P[(i + 1) % nP]
        d = b - a
        seg_n.append(nrm((d[1], -d[0], 0.0)))
    u = 0.0
    for i in range(nP):
        a, b = P[i], P[(i + 1) % nP]
        L = float(np.linalg.norm(b - a))
        if smooth_sides:
            na = nrm(seg_n[i - 1] + seg_n[i]); nb = nrm(seg_n[i] + seg_n[(i + 1) % nP])
        else:
            na = nb = seg_n[i]
        q = [(a[0], a[1], -h), (b[0], b[1], -h), (b[0], b[1], h), (a[0], a[1], h)]
        uv = [(u, 0), (u + L, 0), (u + L, depth), (u, depth)]
        add_tri(ch, M, [q[0], q[1], q[2]], [na, nb, nb], [uv[0], uv[1], uv[2]])
        add_tri(ch, M, [q[0], q[2], q[3]], [na, nb, na], [uv[0], uv[2], uv[3]])
        u += L


def tube(part, mat, path, radius, sides, flags=(), radii=None, cap=True):
    """Rohr entlang einer Polylinie (Modell-Koordinaten), weiche Normalen; radii = Radius je Punkt (verjuengt)"""
    pts = [np.asarray(p, dtype=float) for p in path]
    rr = radii or [radius] * len(pts)
    ch = part.chart(mat, flags)
    frames = []
    up = np.array([0.0, 1.0, 0.0])
    for i, p in enumerate(pts):
        t = nrm((pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]))
        ref = up if abs(np.dot(t, up)) < 0.9 else np.array([1.0, 0.0, 0.0])
        a = nrm(np.cross(t, ref)); b = np.cross(t, a)
        frames.append((p, a, b))
    arc = [0.0]
    for i in range(1, len(pts)):
        arc.append(arc[-1] + float(np.linalg.norm(pts[i] - pts[i - 1])))
    circ = 2 * math.pi * max(rr)
    for i in range(len(pts) - 1):
        (p0, a0, b0), (p1, a1, b1) = frames[i], frames[i + 1]
        for j in range(sides):
            t0, t1 = 2 * math.pi * j / sides, 2 * math.pi * (j + 1) / sides
            def V(p, a, b, r, t):
                d = a * math.cos(t) + b * math.sin(t)
                return p + d * r, d
            A, nA = V(p0, a0, b0, rr[i], t0); B, nB = V(p0, a0, b0, rr[i], t1)
            C, nC = V(p1, a1, b1, rr[i + 1], t1); D, nD = V(p1, a1, b1, rr[i + 1], t0)
            u0, u1 = circ * j / sides, circ * (j + 1) / sides
            add_tri(ch, M_id(), [A, B, C], [nA, nB, nC], [(u0, arc[i]), (u1, arc[i]), (u1, arc[i + 1])])
            add_tri(ch, M_id(), [A, C, D], [nA, nC, nD], [(u0, arc[i]), (u1, arc[i + 1]), (u0, arc[i + 1])])
    if cap:
        for i, sgn in ((0, -1), (len(pts) - 1, 1)):
            p, a, b = frames[i]
            if rr[i] < 0.03:
                continue
            ring = [p + (a * math.cos(2 * math.pi * j / sides) + b * math.sin(2 * math.pi * j / sides)) * rr[i] for j in range(sides)]
            t = nrm(pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]) * sgn
            flat_poly(part, mat, ring if sgn > 0 else list(reversed(ring)), M_id(), flags, normal=t)


def cloth(part, mat, w, h, nx, ny, disp, M, bottom=None, back_mat=None):
    """Stoffbahn in der lokalen xy-Ebene (x 0..w, y 0..-h nach unten), Auslenkung disp(x, y) entlang z, beidseitig.
    bottom(x) = Unterkante (0..h) fuer Schwalbenschwanz/Spitzen. Insel-Koordinaten = ungefaltete Stofflage (Emblem unverzerrt)."""
    grid = np.zeros((ny + 1, nx + 1, 3))
    flat = np.zeros((ny + 1, nx + 1, 2))
    for j in range(ny + 1):
        for i in range(nx + 1):
            x = w * i / nx
            hb = bottom(x) if bottom else h
            y = -hb * j / ny
            grid[j, i] = (x, y, disp(x, y))
            flat[j, i] = (x, -y)
    # weiche Normalen aus dem Gitter
    nrmg = np.zeros_like(grid)
    for j in range(ny + 1):
        for i in range(nx + 1):
            dx = grid[j, min(i + 1, nx)] - grid[j, max(i - 1, 0)]
            dy = grid[max(j - 1, 0), i] - grid[min(j + 1, ny), i]
            nrmg[j, i] = nrm(np.cross(dx, dy))
    for side in (1, -1):
        ch = part.chart(mat if side > 0 or back_mat is None else back_mat, {'cloth', 'front' if side > 0 else 'back'})
        for j in range(ny):
            for i in range(nx):
                a, b, c, d = (j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)
                def V(k):
                    uvx = flat[k][0] if side > 0 else w - flat[k][0]
                    return grid[k], nrmg[k] * side, (uvx, flat[k][1])
                vs = [V(a), V(b), V(c), V(d)]
                if side < 0:
                    vs = [vs[0], vs[3], vs[2], vs[1]]
                add_tri(ch, M, [vs[0][0], vs[1][0], vs[2][0]], [vs[0][1], vs[1][1], vs[2][1]], [vs[0][2], vs[1][2], vs[2][2]])
                add_tri(ch, M, [vs[0][0], vs[2][0], vs[3][0]], [vs[0][1], vs[2][1], vs[3][1]], [vs[0][2], vs[2][2], vs[3][2]])


# ---------------------------------------------------------------------------------------------------------------------------------
# Die Teile
# ---------------------------------------------------------------------------------------------------------------------------------
def part_troop():
    p = Part('modexttroop')
    # Riffelblech-Boden
    cbox(p, 'tread', (20, 1.2, 26), 0.35, M_t(0, 0.6, 0), edge_mat='steel', skip=('-y',))
    # schraege Seitenplatten (WW2-Halbketten-Aufbau): Profil in (z, y), Dicke entlang x, nach aussen geneigt
    side = [(-13.0, 0.0), (13.0, 0.0), (13.0, 9.6), (-8.5, 9.6), (-13.0, 6.2)]
    for sgn in (1, -1):
        M = mul(M_t(sgn * 9.6, 0.9, 0), M_rz(-sgn * math.radians(11)), M_ry(math.pi / 2 * sgn), M_t(0, 0, 0))
        # Polygon in xy (x = z-Richtung des Fahrzeugs nach vorn negativ)
        poly = [(-sgn * z, y) for z, y in side]
        extrude(p, 'paint', poly, 1.0, M)
        # Haltegriff aussen oben
        top = [tp(M, (-sgn * z, 9.0, 0)) for z in (-6.0, 10.5)]
        out = tn(M, (0, 0, 1)) * 0.9
        rail = [top[0], top[0] + out, top[1] + out, top[1]]
        tube(p, 'steel', rail, 0.32, 7)
    # Front: schraege Panzerplatte mit Sehschlitz-Klappe
    fpoly = [(-9.6, 0.0), (9.6, 0.0), (10.7, 6.6), (-10.7, 6.6)]
    Mf = mul(M_t(0, 0.9, -12.7), M_rx(math.radians(28)))
    extrude(p, 'paint', fpoly, 1.0, Mf)
    cbox(p, 'steel', (7.0, 1.4, 0.7), 0.25, mul(Mf, M_t(0, 4.6, -0.75)))
    # Heck: Platte mit Tuer, Scharnieren, Griff
    rpoly = [(-9.4, 0.0), (9.4, 0.0), (11.2, 9.2), (-11.2, 9.2)]
    Mr = M_t(0, 0.9, 12.6)
    extrude(p, 'paint', rpoly, 1.0, Mr)
    cbox(p, 'paint', (7.6, 7.6, 0.5), 0.2, M_t(0, 5.0, 13.3), edge_mat='paint')
    for y in (2.4, 7.6):
        lathe(p, 'steel', [(-0.7, 0.32), (0.7, 0.32)], 7, mul(M_t(-3.9, y + 0.9, 13.45), M_rz(math.pi / 2)))
    tube(p, 'steel', [(2.2, 5.6, 13.5), (2.2, 5.6, 14.3), (3.5, 5.6, 14.3), (3.5, 5.6, 13.5)], 0.22, 6)
    # Sitzbaenke innen
    for sgn in (1, -1):
        cbox(p, 'paintdk', (3.0, 2.6, 19.0), 0.4, M_t(sgn * 6.3, 1.2 + 1.3, 1.0), skip=('-y',))
        cbox(p, 'rubber', (2.6, 0.5, 18.4), 0.2, M_t(sgn * 6.3, 3.95, 1.0), skip=('-y',))
    # Kanister am Heck aussen
    for x in (-6.2, 6.2):
        cbox(p, 'jerry', (3.2, 4.4, 1.9), 0.45, M_t(x, 3.4, 14.25))
        lathe(p, 'steel', [(0.0, 0.36), (0.5, 0.36), (0.5, 0.0)], 7, M_t(x + 0.9, 5.6, 14.25))
    return p


def part_era():
    p = Part('modextera')
    cbox(p, 'steel', (20, 1.0, 22), 0.3, M_t(0, 0.5, 0), skip=('-y',))
    for sgn in (1, -1):     # vordere und hintere Schraege
        Ms = mul(M_t(0, 3.5, sgn * 5.4), M_rx(sgn * math.radians(25)))
        cbox(p, 'paintdk', (19.0, 0.7, 10.6), 0.25, mul(Ms, M_t(0, 0.35, 0)))
        for cx in (-6.2, 0.0, 6.2):
            for cz in (-2.55, 2.55):
                cbox(p, 'era', (5.7, 1.7, 4.7), 0.38, mul(Ms, M_t(cx, 0.7 + 0.85, cz)), skip=('-y',))
        # Stuetzen
        for cx in (-8.5, 8.5):
            cbox(p, 'steel', (1.0, 3.4, 1.0), 0.2, M_t(cx, 2.7, sgn * 2.6))
    # Firstleiste
    cbox(p, 'steel', (19.5, 1.2, 2.0), 0.35, M_t(0, 6.0, 0))
    return p


def part_spare():
    p = Part('modextspare')
    # Rahmen aus Vierkantrohr
    for x in (-8.5, 8.5):
        cbox(p, 'steel', (1.2, 1.2, 20.0), 0.3, M_t(x, 0.6, 0), skip=('-y',))
    for z in (-9.4, 9.4):
        cbox(p, 'steel', (16.0, 1.2, 1.2), 0.3, M_t(0, 0.6, z), skip=('-y',))
    # Ersatz-Laufrolle liegend: Gummireifen + Stahlnabe
    prof = [(0.0, 2.0), (0.0, 4.2), (0.35, 5.25), (1.2, 5.6), (2.05, 5.25), (2.4, 4.2), (2.4, 2.0)]
    lathe(p, 'rubber', prof, 18, M_t(-4.0, 1.2, -3.0), close_ends=False, sharp=60)
    hub = [(0.0, 0.0), (0.0, 2.05), (2.4, 2.05), (2.65, 1.6), (2.75, 0.9), (2.75, 0.0)]
    lathe(p, 'steel', hub, 12, M_t(-4.0, 1.2, -3.0), close_ends=False)
    for k in range(5):      # Radbolzen
        a = 2 * math.pi * k / 5
        lathe(p, 'brass', [(0.0, 0.3), (0.3, 0.3), (0.3, 0.0)], 6, M_t(-4.0 + 1.25 * math.cos(a), 3.95, -3.0 - 1.25 * math.sin(a)))
    # Werkzeugkiste mit Deckelfuge und Verschluessen
    cbox(p, 'paint', (7.4, 4.6, 6.0), 0.45, M_t(4.6, 1.2 + 2.3, -3.2), skip=('-y',))
    for x in (2.6, 6.6):
        cbox(p, 'steel', (0.9, 1.4, 0.5), 0.15, M_t(x, 4.6, -6.3))
    for x in (3.0, 6.2):    # Spanngurte
        cbox(p, 'rubber', (0.7, 4.7, 6.1), 0.1, M_t(x, 1.2 + 2.35, -3.2), skip=('-y',))
    # gestapelte Ersatz-Kettenglieder
    for k in range(3):
        cbox(p, 'tread', (8.0, 0.75, 2.8), 0.22, mul(M_t(1.0, 1.2 + 0.38 + k * 0.8, 5.0 + 0.25 * k), M_ry(0.06 * (k - 1))), edge_mat='steel')
    # stehender Kanister
    cbox(p, 'jerry', (3.2, 5.0, 2.0), 0.45, M_t(-5.6, 1.2 + 2.5, 6.0))
    lathe(p, 'steel', [(0.0, 0.36), (0.5, 0.36), (0.5, 0.0)], 7, M_t(-4.8, 1.2 + 5.0, 6.0))
    return p


def mount_clamp(p, M=None, r=2.4):
    M = M_id() if M is None else M
    lathe(p, 'steel', [(0.0, r), (0.6, r), (0.9, r * 0.8), (1.6, r * 0.62), (2.4, r * 0.55), (2.6, r * 0.45)], 12, M)


def part_standard():
    p = Part('modcosstandard')
    mount_clamp(p)
    lathe(p, 'steel', [(2.6, 0.55), (39.5, 0.5)], 8, M_id(), close_ends=False)
    # Spitze (Lanzenspitze) und Zierring
    lathe(p, 'brass', [(39.5, 0.75), (40.1, 0.95), (40.6, 0.5), (41.2, 0.62), (44.6, 0.0)], 8, M_id(), close_ends=True)
    # Querstange mit Zierknaeufen
    tube(p, 'brass', [(-7.2, 36.0, 0.0), (7.2, 36.0, 0.0)], 0.38, 8)
    for x in (-7.2, 7.2):
        lathe(p, 'brass', [(-0.6, 0.0), (-0.45, 0.45), (0.0, 0.62), (0.45, 0.45), (0.6, 0.0)], 8, mul(M_t(x, 36.0, 0), M_rz(math.pi / 2)))
    # Standarten-Tuch mit Schwalbenschwanz, leicht gewellt
    W, H = 13.0, 18.5
    def bottom(x):
        t = x / W
        return H - 3.0 * (1.0 - abs(1.0 - 2.0 * ((t * 2) % 1.0)))   # zwei Spitzen
    def disp(x, y):
        return 0.55 * math.sin(x * 0.55 + y * 0.18) * (0.3 + 0.7 * min(1.0, -y / H)) + 0.25 * math.sin(y * 0.6)
    cloth(p, 'cloth_col', W, H, 12, 12, disp, M_t(-W / 2, 35.6, -1.0), bottom=bottom)
    # Quasten-Baender an den Enden der Querstange
    for x in (-7.0, 7.0):
        cloth(p, 'cloth_blk', 1.1, 9.0, 1, 6, lambda xx, yy: 0.3 * math.sin(yy * 0.7), M_t(x - 0.55, 35.6, -0.2))
    return p


def part_banner():
    p = Part('modcosbanner')
    mount_clamp(p)
    lathe(p, 'steel', [(2.6, 0.5), (38.0, 0.45)], 8, M_id(), close_ends=False)
    lathe(p, 'chrome', [(38.0, 0.0), (38.0, 0.6), (38.4, 0.9), (39.2, 1.0), (40.0, 0.9), (40.6, 0.0)], 8, M_id(), close_ends=False)
    # Fahne weht nach hinten (+z): Tuch in der yz-Ebene, Wellen entlang x
    W, H = 16.0, 10.0
    def disp(x, y):
        t = x / W
        return 1.1 * t * math.sin(x * 0.62 - 0.6) + 0.25 * math.sin(y * 0.5 + x * 0.3)
    cloth(p, 'cloth_prj', W, H, 14, 8, disp, mul(M_t(0.0, 37.4, 0.4), M_ry(-math.pi / 2)))
    # Fahnenringe am Mast
    for y in (36.8, 32.4, 28.0):
        lathe(p, 'brass', [(-0.25, 0.62), (0.25, 0.62), (0.25, 0.48), (-0.25, 0.48), (-0.25, 0.62)], 8, M_t(0, y, 0), close_ends=False, sharp=30)
    return p


def part_statue():
    p = Part('modcosstatue')
    cbox(p, 'nexus_stone', (14.0, 3.0, 14.0), 0.5, M_t(0, 1.5, 0), skip=('-y',))
    cbox(p, 'nexus_stone', (10.0, 2.6, 10.0), 0.45, M_t(0, 4.3, 0), skip=('-y',))
    # Gewand / Rumpf als facettierte Sechskant-Kegelstuempfe
    lathe(p, 'nexus_stone', [(5.6, 3.6), (12.6, 2.2), (16.6, 3.1)], 6, M_t(0, 0, 0), sharp=20, close_ends=False, facet=True)
    cbox(p, 'nexus_stone', (9.4, 1.6, 3.4), 0.5, M_t(0, 17.3, 0))
    # Kopf: Achtkant-Doppelpyramide mit leuchtendem Visier (Band in der Insel)
    lathe(p, 'nexus_head', [(18.1, 0.0), (18.5, 1.4), (20.1, 2.05), (20.9, 1.95), (22.9, 0.0)], 8, M_id(), sharp=80, close_ends=False, facet=True)
    lathe(p, 'steel', [(16.6, 0.9), (18.3, 0.9)], 8, M_id(), close_ends=False)   # Hals
    # Heiligenschein-Ring (Torus) mit leuchtender Innenkante
    ring = []
    for k in range(13):
        t = 2 * math.pi * k / 12
        ring.append((20.6 + 0.5 * math.sin(t), 3.6 + 0.5 * math.cos(t)))
    lathe(p, 'halo', ring, 20, mul(M_t(0, 20.6, 0.3), M_rx(0.2), M_t(0, -20.6, 0)), sharp=179, close_ends=False)
    # Klingen-Fluegel hinten
    blade = [(0.0, 0.0), (1.4, 0.3), (5.6, 6.5), (6.4, 10.5), (3.6, 7.2), (0.3, 2.4)]
    for sgn in (1, -1):
        M = mul(M_t(sgn * 2.4, 15.6, 1.4), M_ry(sgn * math.radians(18)), M_s(sgn, 1, 1))
        extrude(p, 'chrome', blade, 0.5, M)
    return p


def part_wings():
    p = Part('modcoswings')
    cbox(p, 'steel', (5.0, 3.0, 7.0), 0.6, M_t(0, 1.5, 1.0), skip=('-y',))
    lathe(p, 'steel', [(0.0, 1.3), (0.9, 1.3), (1.3, 0.9), (1.3, 0.0)], 10, mul(M_t(0, 1.6, 1.0), M_rz(math.pi / 2), M_t(0, 2.5, 0)))
    feathers = [
        [(0.0, 0.0), (6.0, 1.6), (13.5, 4.4), (17.5, 9.0), (11.5, 5.8), (0.0, 2.4)],
        [(0.0, -0.4), (6.0, 0.4), (12.0, 1.8), (15.5, 5.2), (10.0, 3.2), (0.0, 1.6)],
        [(0.0, -0.8), (5.5, -0.8), (10.5, -0.6), (13.0, 1.8), (8.5, 1.0), (0.0, 0.8)],
        [(0.0, -1.2), (4.5, -2.0), (8.5, -2.8), (10.0, -0.6), (6.5, -0.6), (0.0, 0.0)],
    ]
    for sgn in (1, -1):
        base = mul(M_t(sgn * 2.4, 2.0, 1.6), M_ry(sgn * math.radians(-28)), M_rz(sgn * math.radians(22)), M_s(sgn, 1, 1))
        for k, f in enumerate(feathers):
            extrude(p, 'paint', f, 0.55, mul(base, M_t(0, -k * 0.55, 0.62 * k)), side_mat='chrome', side_flags=())
    return p


def part_spikes():
    p = Part('modcosspikes')
    cbox(p, 'paint', (18.0, 1.2, 18.0), 0.4, M_t(0, 0.6, 0), skip=('-y',))
    spikes = []
    for k in range(8):
        a = 2 * math.pi * k / 8 + math.pi / 8
        spikes.append((6.6 * math.cos(a), 6.6 * math.sin(a), 7.5 + 1.2 * (k % 2), math.radians(22), a))
    for k in range(4):
        a = 2 * math.pi * k / 4
        spikes.append((2.4 * math.cos(a), 2.4 * math.sin(a), 6.0, math.radians(8), a))
    for x, z, h, tilt, a in spikes:
        M = mul(M_t(x, 1.2, z), M_ry(-a), M_rz(-tilt))
        # Schweissnaht-Wulst, Kegel mit leichtem Bauch, scharfe Spitze
        lathe(p, 'steel', [(-0.05, 1.45), (0.2, 1.5), (0.45, 1.25), (0.5, 1.1)], 8, M, close_ends=False, sharp=89)
        lathe(p, 'spike', [(0.45, 1.1), (h * 0.35, 0.78), (h * 0.75, 0.32), (h, 0.0)], 7, M, close_ends=False, sharp=60)
    return p


def part_antenna():
    p = Part('modcosantenna')
    cbox(p, 'paintdk', (7.0, 3.2, 5.2), 0.45, M_t(0, 1.6, 1.0), skip=('-y',))
    for x in (-1.8, 0.0, 1.8):       # Drehknoepfe vorn
        lathe(p, 'rubber', [(0.0, 0.45), (0.5, 0.45), (0.55, 0.35), (0.55, 0.0)], 7, mul(M_t(x, 1.7, -1.6), M_rx(-math.pi / 2)))
    # Peitschenantennen: Federfuss + verjuengte, leicht nach hinten gebogene Rute
    for x, z, L, tip in ((-2.2, 2.4, 30.0, 'led'), (2.2, 2.4, 22.0, 'chrome'), (0.0, -0.6, 15.0, 'chrome')):
        lathe(p, 'steel', [(3.2, 0.75), (3.6, 0.75), (3.8, 0.5), (5.6, 0.42), (5.8, 0.25)], 8, M_t(x, 0, z), close_ends=False)
        path, radii = [], []
        for k in range(7):
            t = k / 6.0
            path.append((x, 5.8 + L * t, z + 2.2 * L / 30.0 * t * t))
            radii.append(0.2 * (1 - t) + 0.07 * t)
        tube(p, 'steel', path, 0.2, 5, radii=radii)
        tx, ty, tzz = path[-1]
        lathe(p, tip, [(-0.35, 0.0), (-0.2, 0.3), (0.0, 0.36), (0.2, 0.3), (0.35, 0.0)], 6, M_t(tx, ty + 0.3, tzz))
    # Messer-Antenne (Flosse)
    fin = [(0.0, 0.0), (3.0, 0.0), (0.6, 4.8), (0.0, 4.8)]
    extrude(p, 'paintdk', fin, 0.35, mul(M_t(0.0, 3.2, 3.4), M_ry(math.pi / 2)))
    return p


PARTS = [part_troop, part_era, part_spare, part_standard, part_banner, part_statue, part_wings, part_spikes, part_antenna]


# ---------------------------------------------------------------------------------------------------------------------------------
# Packen: alle Inseln eines Teils mit gemeinsamer Texeldichte in seine Zelle
# ---------------------------------------------------------------------------------------------------------------------------------
def pack(part, cell_x, cell_y):
    boxes = []
    for ci, ch in enumerate(part.charts):
        uv = np.array([v[2] for t in ch.tris for v in t])
        mn, mx = uv.min(0), uv.max(0)
        w, h = mx - mn
        rot = h > w * 1.15
        boxes.append((ci, mn, (h, w) if rot else (w, h), rot))
    area = sum(b[2][0] * b[2][1] for b in boxes)
    s = math.sqrt((CELL - 2 * PAD) ** 2 * 0.62 / max(area, 1e-6))
    order = sorted(boxes, key=lambda b: -b[2][1])
    for _ in range(200):
        place = {}
        x = y = PAD; shelf = 0; ok = True
        for ci, mn, (w, h), rot in order:
            pw, ph = max(2, int(math.ceil(w * s))) + PAD, max(2, int(math.ceil(h * s))) + PAD
            if x + pw > CELL:
                x = PAD; y += shelf; shelf = 0
            if y + ph > CELL or pw > CELL:
                ok = False; break
            place[ci] = (x, y)
            x += pw; shelf = max(shelf, ph)
        if ok:
            break
        s *= 0.97
    # Inseln setzen: Pixel-Koordinaten im Atlas
    part.texel = s
    for ci, mn, (w, h), rot in boxes:
        ox, oy = place[ci]
        ch = part.charts[ci]
        nt = []
        for t in ch.tris:
            vv = []
            for (pp, nn, (u, v)) in t:
                lu, lv = u - mn[0], v - mn[1]
                if rot:
                    lu, lv = (v - mn[1]), (u - mn[0])
                px = cell_x * CELL + ox + lu * s + PAD / 2.0
                py = cell_y * CELL + oy + lv * s + PAD / 2.0
                vv.append((pp, nn, (u, v), (px, py)))
            nt.append(vv)
        ch.ptris = nt
        ch.rot = rot
        ch.size = (w, h)
    return s


# ---------------------------------------------------------------------------------------------------------------------------------
# Rastern: je Texel Material, Insel, Insel-Koordinaten, Lage, Normale
# ---------------------------------------------------------------------------------------------------------------------------------
class Buf:
    def __init__(self):
        S = ATLAS
        self.chart = -np.ones((S, S), np.int32)      # globale Insel-Nummer
        self.cu = np.zeros((S, S)); self.cv = np.zeros((S, S))
        self.pos = np.zeros((S, S, 3)); self.nrm = np.zeros((S, S, 3))
        self.charts = []                              # (part, chart)


def raster(buf, part):
    for ch in part.charts:
        gid = len(buf.charts)
        buf.charts.append((part, ch))
        for t in ch.ptris:
            P = np.array([v[3] for v in t])            # Pixel
            x0, y0 = np.floor(P.min(0) - 1.0).astype(int)
            x1, y1 = np.ceil(P.max(0) + 1.0).astype(int)
            x0, y0 = max(x0, 0), max(y0, 0); x1, y1 = min(x1, ATLAS - 1), min(y1, ATLAS - 1)
            if x1 < x0 or y1 < y0:
                continue
            xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            (ax, ay), (bx, by), (cx, cy) = P
            den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if abs(den) < 1e-9:
                continue
            l0 = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / den
            l1 = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / den
            l2 = 1 - l0 - l1
            # leicht aufgeweitet: Raender bekommen Werte, die Polsterung fuellt der Rest
            eps = 0.75 / max(1.0, math.sqrt(abs(den)))
            m = (l0 >= -eps) & (l1 >= -eps) & (l2 >= -eps)
            if not m.any():
                continue
            L = np.clip(np.stack([l0, l1, l2], -1), 0, None)
            L /= L.sum(-1, keepdims=True)
            sl = (slice(y0, y1 + 1), slice(x0, x1 + 1))
            uv = np.array([v[2] for v in t]); pp = np.array([v[0] for v in t]); nn = np.array([v[1] for v in t])
            cu = L @ uv[:, 0]; cv = L @ uv[:, 1]
            pos = L @ pp; nr = L @ nn
            # Vorrang: innen liegende Texel nicht von aufgeweiteten Nachbarn ueberschreiben
            inside = (l0 >= 0) & (l1 >= 0) & (l2 >= 0)
            cur = buf.chart[sl]
            w = m & (inside | (cur < 0))
            buf.chart[sl][w] = gid
            buf.cu[sl][w] = cu[w]; buf.cv[sl][w] = cv[w]
            buf.pos[sl][w] = pos[w]; buf.nrm[sl][w] = nr[w]


# ---------------------------------------------------------------------------------------------------------------------------------
# Umgebungsverdeckung: Strahlen gegen das eigene Modell und das Fahrzeugdach (y = 0)
# ---------------------------------------------------------------------------------------------------------------------------------
def hemi_dirs(k=20, seed=7):
    rng = np.random.default_rng(seed)
    d = []
    for i in range(k):
        u1 = (i + rng.random()) / k; u2 = rng.random()
        r = math.sqrt(u1); phi = 2 * math.pi * u2
        d.append((r * math.cos(phi), r * math.sin(phi), math.sqrt(max(0.0, 1 - u1))))
    return np.array(d)


def bake_ao(part, buf, cell_x, cell_y, maxd=7.0, stride=3):
    T = np.array([[v[0] for v in t] for ch in part.charts for t in ch.tris])     # (n, 3, 3)
    v0 = T[:, 0]; e1 = T[:, 1] - v0; e2 = T[:, 2] - v0
    sl = (slice(cell_y * CELL, (cell_y + 1) * CELL), slice(cell_x * CELL, (cell_x + 1) * CELL))
    cmask = buf.chart[sl] >= 0
    ys, xs = np.nonzero(cmask)
    sel = (ys % stride == stride // 2) & (xs % stride == stride // 2)
    ys, xs = ys[sel], xs[sel]
    P = buf.pos[sl][ys, xs]; N = buf.nrm[sl][ys, xs]
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    H = hemi_dirs()
    ao = np.zeros(len(P))
    up = np.where(np.abs(N[:, 1:2]) < 0.9, np.array([[0, 1.0, 0]]), np.array([[1.0, 0, 0]]))
    A = np.cross(N, up); A /= np.linalg.norm(A, axis=1, keepdims=True) + 1e-9
    B = np.cross(N, A)
    O = P + N * 0.06
    CH = 768
    for i0 in range(0, len(P), CH):
        o = O[i0:i0 + CH]; a = A[i0:i0 + CH]; b = B[i0:i0 + CH]; n = N[i0:i0 + CH]
        occ = np.zeros(len(o))
        for d in H:
            D = a * d[0] + b * d[1] + n * d[2]                           # (c, 3)
            pv = np.cross(D[:, None, :], e2[None])                        # (c, t, 3)
            det = np.einsum('ctk,tk->ct', pv, e1)
            inv = 1.0 / np.where(np.abs(det) < 1e-9, 1e-9, det)
            tv = o[:, None, :] - v0[None]
            u = np.einsum('ctk,ctk->ct', tv, pv) * inv
            qv = np.cross(tv, e1[None])
            v = np.einsum('ck,ctk->ct', D, qv) * inv
            t = np.einsum('tk,ctk->ct', e2, qv) * inv
            hit = (np.abs(det) > 1e-9) & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-3) & (t < maxd)
            tmin = np.where(hit, t, np.inf).min(1)
            # Fahrzeugdach
            gt = np.where(D[:, 1] < -1e-4, -o[:, 1] / np.where(D[:, 1] < -1e-4, D[:, 1], -1.0), np.inf)
            gt = np.where(gt > 0, gt, np.inf)
            tmin = np.minimum(tmin, gt)
            occ += np.where(tmin < maxd, 1.0 - (tmin / maxd) ** 2, 0.0)
        ao[i0:i0 + CH] = 1.0 - occ / len(H)
    # auf volle Aufloesung: naechster Messpunkt derselben Insel (ueber Abstandskarte), danach leicht geglaettet
    full = np.full(cmask.shape, np.nan)
    full[ys, xs] = ao
    known = ~np.isnan(full)
    idx = ndimage.distance_transform_edt(~known, return_distances=False, return_indices=True)
    filled = full[idx[0], idx[1]]
    sm = ndimage.gaussian_filter(filled, 1.0)
    return np.clip(sm, 0, 1)


# ---------------------------------------------------------------------------------------------------------------------------------
# Materialien: Farbe, Hoehe (-> Normalenkarte), Glanz, Spielerfarben-Maske, Leuchten
# ---------------------------------------------------------------------------------------------------------------------------------
def hash2(ix, iy, seed):
    h = (ix * 374761393 + iy * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def vnoise(x, y, seed):
    ix, iy = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64)
    fx, fy = x - ix, y - iy
    sx, sy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = hash2(ix, iy, seed); b = hash2(ix + 1, iy, seed); c = hash2(ix, iy + 1, seed); d = hash2(ix + 1, iy + 1, seed)
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy


def fbm(x, y, seed, oct=4):
    s, a, f, tot = 0.0, 0.5, 1.0, 0.0
    for o in range(oct):
        s = s + a * vnoise(x * f, y * f, seed + o * 17)
        tot += a; a *= 0.5; f *= 2.03
    return s / tot


def rivets(cu, cv, w, h, inset=0.75, step=2.4, r=0.26):
    """Nietreihen entlang der Insel-Raender (nur auf groesseren Flaechen) -> Hoehe 0..1"""
    out = np.zeros_like(cu)
    if w < 4.0 or h < 3.0:
        return out
    for (a, L, other, ol) in ((cu, w, cv, h), (cv, h, cu, w)):
        n = max(1, int((L - 2 * inset) / step))
        sp = (L - 2 * inset) / n
        t = (a - inset) / sp
        k = np.clip(np.round(t), 0, n)
        da = (t - k) * sp
        for edge in (inset, ol - inset):
            dd = np.sqrt(da ** 2 + (other - edge) ** 2)
            out = np.maximum(out, np.clip(1 - (dd / r) ** 2, 0, 1))
    return np.sqrt(out)


def emblem_collective(x, y):
    """Kriegsstandarte des Kollektivs (eigener Entwurf): Zahnrad-Ring mit Dreizack-Stern. x, y in 0..1 (Tuch), Rueckgabe Masken"""
    cx, cy = x - 0.5, y - 0.40
    r = np.sqrt(cx ** 2 + (cy * 1.0) ** 2)
    a = np.arctan2(cy, cx)
    teeth = 0.012 * np.sign(np.sin(a * 10))
    ring = (r > 0.22 + teeth) & (r < 0.31 + teeth * 1.6)
    star = np.zeros_like(x, dtype=bool)
    for k in range(3):
        ang = -math.pi / 2 + 2 * math.pi * k / 3
        dx, dy = math.cos(ang), math.sin(ang)
        along = cx * dx + cy * dy
        perp = np.abs(-cx * dy + cy * dx)
        star |= (along > -0.02) & (along < 0.19) & (perp < 0.05 * (1 - along / 0.21))
    core = r < 0.05
    border = (x < 0.07) | (x > 0.93) | (y < 0.06)
    piping = ((x > 0.075) & (x < 0.09)) | ((x > 0.91) & (x < 0.925)) | ((y > 0.065) & (y < 0.08))
    return ring | border, star | core | piping


def emblem_project(x, y):
    """Banner des Projekts (eigener Entwurf): weisser Ring mit doppeltem Aufwaerts-Winkel, schmaler weisser Rand"""
    cx, cy = (x - 0.42) * 1.6, y - 0.5
    r = np.sqrt(cx ** 2 + cy ** 2)
    ring = (r > 0.30) & (r < 0.36)
    chev = np.zeros_like(x, dtype=bool)
    for off in (0.0, 0.16):
        yy = cy + 0.08 - off
        chev |= (np.abs(yy + np.abs(cx) * 0.9) < 0.045) & (np.abs(cx) < 0.2)
    border = (x < 0.025) | (x > 0.975) | (y < 0.04) | (y > 0.96)
    hoist = x < 0.06
    return ring | chev | border, hoist


def circuit(cu, cv, seed, cellsz=2.3):
    """leuchtende Leiterbahnen (Nexus): Manhattan-Bahnen je Zelle -> Abstand zur Bahn"""
    gx, gy = np.floor(cu / cellsz).astype(np.int64), np.floor(cv / cellsz).astype(np.int64)
    fx, fy = cu / cellsz - gx, cv / cellsz - gy
    hx = hash2(gx, gy, seed); hy = hash2(gx, gy, seed + 5)
    d = np.full(cu.shape, 9.0)
    horiz = hx > 0.45
    d = np.where(horiz, np.minimum(d, np.abs(fy - 0.5)), d)
    vert = hy > 0.55
    d = np.where(vert, np.minimum(d, np.abs(fx - 0.5)), d)
    node = (hx > 0.8)
    d = np.where(node, np.minimum(d, np.sqrt((fx - 0.5) ** 2 + (fy - 0.5) ** 2) - 0.08), d)
    return d * cellsz


def shade(buf, ao_full):
    S = ATLAS
    col = np.zeros((S, S, 3)); hgt = np.zeros((S, S)); spc = np.zeros((S, S)); tcm = np.zeros((S, S)); glw = np.zeros((S, S, 3))
    for gid, (part, ch) in enumerate(buf.charts):
        m = buf.chart == gid
        if not m.any():
            continue
        cu, cv = buf.cu[m], buf.cv[m]
        if ch.rot:
            pass
        pos = buf.pos[m]
        w, h = ch.size if not ch.rot else (ch.size[1], ch.size[0])
        uvs = np.array([v[2] for t in ch.tris for v in t]); mn = uvs.min(0); mx = uvs.max(0)
        w, h = (mx - mn)
        lu, lv = cu - mn[0], cv - mn[1]
        seed = (gid * 7919 + 13) % 100000
        n1 = fbm(cu * 0.9, cv * 0.9, seed, 4) - 0.5      # grob
        n2 = fbm(cu * 6.0, cv * 6.0, seed + 3, 3) - 0.5  # fein
        edge = 'edge' in ch.flags
        mat = ch.mat
        C = np.zeros((len(cu), 3)); Hh = np.zeros(len(cu)); Sp = np.zeros(len(cu)); Tc = np.zeros(len(cu)); G = np.zeros((len(cu), 3))
        grime = np.clip(1.0 - pos[:, 1] / 6.0, 0, 1) * 0.18          # Schmutz unten
        if mat in ('paint', 'era'):
            base = 128 + 16 * n1 + 5 * n2
            chips = np.clip((fbm(cu * 0.9, cv * 0.9, seed + 9, 5) - 0.71) * 7, 0, 1)
            # Kratzer: duenne, lange Striche
            scr = np.clip((fbm(cu * 0.35, cv * 9.0, seed + 21, 3) - 0.74) * 10, 0, 1) * 0.6
            if edge:
                wear = np.clip(0.45 + 2.0 * n1 + 0.8 * n2, 0, 1)
            else:
                wear = np.maximum(chips, scr)
            steel = np.stack([138 + 18 * n2, 140 + 18 * n2, 144 + 18 * n2], -1)
            paint = np.stack([base, base, base], -1)
            if mat == 'paint':
                rv = rivets(lu, lv, w, h)
            else:
                rv = rivets(lu, lv, w, h, inset=0.55, step=max(w, h), r=0.3)    # Eckbolzen der Reaktivkacheln
            C = paint * (1 - wear[:, None]) + steel * wear[:, None]
            C = C * (1 - grime[:, None]) + 40 * grime[:, None]
            C += rv[:, None] * 14
            Hh = 0.12 * rv - 0.035 * wear + 0.006 * n2
            Sp = 70 + 16 * n2 + wear * 150 + rv * 90
            Tc = np.clip(235 * (1 - wear) - rv * 50, 0, 255)
        elif mat == 'paintdk':
            b = np.array([62.0, 65.0, 58.0])
            scuff = np.clip((fbm(cu * 1.2, cv * 1.2, seed + 4) - 0.64) * 5, 0, 1)
            C = b[None] * (1 + 0.18 * n1[:, None]) + scuff[:, None] * 35
            if edge:
                C = C * 0.6 + np.array([120.0, 121, 118]) * 0.4
            Hh = 0.005 * n2 - 0.01 * scuff
            Sp = 55 + 20 * n2 + scuff * 60 + (60 if edge else 0)
        elif mat in ('steel', 'spike'):
            brush = fbm(cu * 0.6, cv * 18.0, seed + 2, 3) - 0.5
            b = np.array([92.0, 95.0, 101.0]) if mat == 'steel' else np.array([84.0, 82.0, 80.0])
            C = b[None] + (24 * brush + 10 * n1)[:, None]
            if mat == 'spike':
                # rostige Basis, blank geschliffene Spitze
                tip = np.clip((lv / max(h, 1e-3) - 0.55) * 2.5, 0, 1)
                rust = np.clip(1 - lv / max(h * 0.4, 1e-3), 0, 1) * np.clip(0.5 + 2 * n1, 0, 1)
                C = C * (1 - rust[:, None]) + np.array([96.0, 52, 30])[None] * rust[:, None]
                C = C * (1 - tip[:, None]) + np.array([196.0, 198, 202])[None] * tip[:, None]
                Sp = 150 + 90 * tip - 100 * rust + 20 * brush
            else:
                Sp = 175 + 40 * brush + (50 if edge else 0)
            if edge:
                C = C * 0.7 + 0.3 * np.array([175.0, 178, 184])
            Hh = 0.004 * brush
        elif mat == 'tread':
            # Riffelblech: laengliche Rauten im Wechsel
            q = 1.1
            gx, gy = np.floor(lu / q), np.floor(lv / q)
            fx, fy = lu / q - gx - 0.5, lv / q - gy - 0.5
            alt = ((gx + gy) % 2) == 0
            ax_ = np.where(alt, fx * 0.7 + fy * 0.7, fx * 0.7 - fy * 0.7)
            bx_ = np.where(alt, -fx * 0.7 + fy * 0.7, fx * 0.7 + fy * 0.7)
            d = (ax_ / 0.42) ** 2 + (bx_ / 0.12) ** 2
            bump = np.clip(1 - d, 0, 1) ** 0.5
            C = np.array([104.0, 106.0, 110.0])[None] + (14 * n1 + 6 * n2)[:, None] + bump[:, None] * 48
            C = C * (1 - grime[:, None] * 1.5) + 30 * grime[:, None] * 1.5
            Hh = 0.14 * bump
            Sp = 120 + 110 * bump + 15 * n2
        elif mat == 'rubber':
            C = np.array([27.0, 27.0, 29.0])[None] + (4 * n2 + 3 * n1)[:, None]
            Hh = 0.01 * n2
            Sp = 38 + 8 * n2
        elif mat == 'brass':
            tarn = np.clip(0.5 + 1.8 * n1, 0, 1)
            C = np.array([196.0, 152.0, 76.0])[None] * (1 - 0.35 * tarn[:, None]) + (8 * n2)[:, None]
            Hh = 0.003 * n2
            Sp = 235 - 50 * tarn
        elif mat == 'chrome':
            scr = np.clip((fbm(cu * 0.4, cv * 22.0, seed + 6, 2) - 0.7) * 6, 0, 1)
            C = np.array([196.0, 201.0, 209.0])[None] + (10 * n1)[:, None] - scr[:, None] * 30
            Hh = -0.004 * scr
            Sp = 255 - 30 * scr
        elif mat == 'jerry':
            b = np.array([76.0, 83.0, 56.0])
            # X-Praegung auf den grossen Flaechen
            xn, yn = lu / max(w, 1e-3) - 0.5, lv / max(h, 1e-3) - 0.5
            big = (w > 2.5) and (h > 2.5)
            xp = np.clip(1 - np.minimum(np.abs(xn - yn), np.abs(xn + yn)) / 0.06, 0, 1) if big else np.zeros_like(xn)
            frame = (np.abs(xn) < 0.42) & (np.abs(yn) < 0.42) if big else np.zeros_like(xn, dtype=bool)
            xp = xp * frame
            chips = np.clip((fbm(cu * 1.0, cv * 1.0, seed + 9, 5) - 0.72) * 7, 0, 1)
            wear = np.clip(0.4 + 2 * n1, 0, 1) if edge else chips
            C = b[None] * (1 + 0.15 * n1[:, None]) * (1 - wear[:, None]) + np.array([130.0, 131, 128])[None] * wear[:, None] + xp[:, None] * 10
            Hh = 0.12 * xp - 0.02 * wear
            Sp = 80 + 60 * xp + wear * 120
        elif mat in ('cloth_col', 'cloth_prj', 'cloth_blk'):
            xn = np.clip(lu / max(w, 1e-3), 0, 1); yn = np.clip(lv / max(h, 1e-3), 0, 1)
            weave = 0.5 + 0.25 * (np.sin(cu * 26) + np.sin(cv * 26))
            if mat == 'cloth_col':
                a_mask, b_mask = emblem_collective(xn, yn)
                fld = np.array([128.0, 20.0, 26.0]); am = np.array([22.0, 20.0, 22.0]); bm = np.array([206.0, 160.0, 64.0])
            elif mat == 'cloth_prj':
                a_mask, b_mask = emblem_project(xn, yn)
                fld = np.array([34.0, 60.0, 104.0]); am = np.array([226.0, 230.0, 236.0]); bm = np.array([70.0, 72.0, 76.0])
            else:
                a_mask = np.zeros_like(xn, dtype=bool); b_mask = a_mask
                fld = np.array([24.0, 22.0, 24.0]); am = fld; bm = fld
            C = np.where(a_mask[:, None], am[None], fld[None])
            C = np.where(b_mask[:, None], bm[None], C)
            C = C * (0.9 + 0.12 * weave[:, None]) * (1 + 0.1 * n1[:, None])
            # Saum an den Raendern
            hem = np.clip(1 - np.minimum(np.minimum(lu, w - lu), lv) / 0.35, 0, 1)
            Hh = 0.012 * weave + 0.05 * hem
            Sp = 26 + 10 * weave + np.where(b_mask, 70 if mat == 'cloth_col' else 0, 0)
        elif mat in ('nexus_stone', 'nexus_head'):
            grain = fbm(cu * 1.6, cv * 1.6, seed + 8, 5) - 0.5
            C = np.array([25.0, 27.0, 30.0])[None] + (12 * grain + 4 * n2)[:, None]
            Sp = 205 + 30 * grain
            Hh = 0.003 * n2
            if mat == 'nexus_stone' and w > 2.0 and h > 1.5:
                d = circuit(lu, lv, seed)
                line = np.clip(1 - d / 0.07, 0, 1)
                Hh = Hh - 0.06 * line
                C = C * (1 - 0.5 * line[:, None])
                G = np.array([40.0, 255.0, 130.0])[None] * (line ** 1.5)[:, None]
            if mat == 'nexus_head':
                # Visier: Band um den Kopf
                band = np.clip(1 - np.abs(lv - h * 0.53) / (h * 0.07), 0, 1) * (pos[:, 2] < 0.3)
                G = np.array([60.0, 255.0, 140.0])[None] * (band ** 1.2)[:, None]
                C = C * (1 - band[:, None]) + band[:, None] * np.array([120.0, 255, 170])
                Hh = Hh - 0.04 * band
        elif mat == 'halo':
            C = np.array([190.0, 196.0, 206.0])[None] + (10 * n1)[:, None]
            Sp = 250 + 0 * n1
            # Innenkante leuchtet
            inner = np.clip(1 - np.abs(lv - h * 0.5) / (h * 0.12), 0, 1)
            G = np.array([50.0, 255.0, 140.0])[None] * inner[:, None]
            Hh = 0.002 * n2
        elif mat in ('led',):
            C = np.array([255.0, 60.0, 50.0])[None]
            G = np.array([255.0, 50.0, 30.0])[None] * np.ones((len(cu), 1))
            Sp = 255 + 0 * cu
        else:
            C = np.array([255.0, 0, 255])[None] + 0 * cu[:, None]
        col[m] = C; hgt[m] = Hh; spc[m] = Sp; tcm[m] = Tc; glw[m] = G
    # Normalenkarte aus der Hoehe (je Teil eigene Texeldichte) - Hoehe in Einheiten
    texel = np.ones((S, S))
    for k, (part, ch) in enumerate(buf.charts):
        pass
    for pi, part in enumerate(buf.parts):
        cx, cy = pi % GRID, pi // GRID
        texel[cy * CELL:(cy + 1) * CELL, cx * CELL:(cx + 1) * CELL] = part.texel
    covered = buf.chart >= 0
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * texel
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * texel
    # keine Kanten-Spruenge an Inselgrenzen
    same = (np.roll(buf.chart, -1, 1) == np.roll(buf.chart, 1, 1)) & covered
    gx = np.where(same, gx, 0.0)
    same = (np.roll(buf.chart, -1, 0) == np.roll(buf.chart, 1, 0)) & covered
    gy = np.where(same, gy, 0.0)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    # AO und Hoehlen eindunkeln, Glanz in der Verdeckung zuruecknehmen
    cav = np.clip(0.5 + 6.0 * (hgt - ndimage.uniform_filter(hgt, 5)), 0.0, 1.0)
    shadef = (0.22 + 0.78 * ao_full) * (0.86 + 0.14 * cav)
    col = col * shadef[..., None]
    spc = spc * (0.35 + 0.65 * ao_full)
    return col, nm, spc, tcm, glw


def dilate(img, covered):
    idx = ndimage.distance_transform_edt(~covered, return_distances=False, return_indices=True)
    return img[idx[0], idx[1]]


# ---------------------------------------------------------------------------------------------------------------------------------
# PIE schreiben
# ---------------------------------------------------------------------------------------------------------------------------------
def write_pie(part, path):
    pts, pidx = [], {}
    polys = []
    for ch in part.charts:
        for t in ch.ptris:
            ids = []
            for (p, n, uvl, px) in t:
                key = tuple(round(float(c), 3) for c in p)
                if key not in pidx:
                    pidx[key] = len(pts); pts.append(key)
                ids.append(pidx[key])
            if len(set(ids)) < 3:
                continue
            polys.append((ids, [v[1] for v in t], [(v[3][0] / ATLAS, v[3][1] / ATLAS) for v in t]))
    o = ['PIE 3', 'TYPE 10200', 'TEXTURE 0 %s.png 0 0' % PAGE, 'NORMALMAP 0 %s_nm.png' % PAGE, 'SPECULARMAP 0 %s_spec.png' % PAGE,
         'LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(pts)]
    o += ['\t%g %g %g' % p for p in pts]
    o.append('NORMALS %d' % len(polys))
    o += ['\t' + ' '.join('%g %g %g' % tuple(round(float(c), 4) for c in n) for n in ns) for _, ns, _ in polys]
    o.append('POLYGONS %d' % len(polys))
    o += ['\t200 3 %d %d %d ' % tuple(ids) + ' '.join('%.6f %.6f' % uv for uv in uvs) for ids, _, uvs in polys]
    open(path, 'w').write('\n'.join(o) + '\n')
    return len(pts), len(polys)


def main():
    buf = Buf()
    buf.parts = []
    for i, fn in enumerate(PARTS):
        part = fn()
        cx, cy = i % GRID, i // GRID
        pack(part, cx, cy)
        raster(buf, part)
        buf.parts.append(part)
    ao = np.ones((ATLAS, ATLAS))
    for i, part in enumerate(buf.parts):
        cx, cy = i % GRID, i // GRID
        a = bake_ao(part, buf, cx, cy)
        ao[cy * CELL:(cy + 1) * CELL, cx * CELL:(cx + 1) * CELL] = a
        print('AO', part.name, 'Mittel %.2f' % a[buf.chart[cy * CELL:(cy + 1) * CELL, cx * CELL:(cx + 1) * CELL] >= 0].mean())
    col, nm, spc, tcm, glw = shade(buf, ao)
    covered = buf.chart >= 0
    col = dilate(col, covered); nm = dilate(nm, covered); spc = dilate(spc, covered); tcm = dilate(tcm, covered); glw = dilate(glw, covered)
    td = os.path.join(ROOT, 'data', 'base', 'modtex')
    Image.fromarray(col.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '.png'), optimize=True)
    Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_nm.png'), optimize=True)
    Image.fromarray(np.repeat(spc.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save(os.path.join(td, PAGE + '_spec.png'), optimize=True)
    Image.fromarray(tcm.clip(0, 255).astype(np.uint8)).save(os.path.join(td, 'page-2924_tcmask.png'), optimize=True)
    Image.fromarray(glw.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_glow.png'), optimize=True)
    for part in buf.parts:
        n, t = write_pie(part, os.path.join(ROOT, 'data', 'base', 'components', 'weapons', part.name + '.pie'))
        print(part.name, 'Punkte', n, 'Dreiecke', t, 'Texel/Einheit %.1f' % part.texel)
    print('ok')


if __name__ == '__main__':
    main()
