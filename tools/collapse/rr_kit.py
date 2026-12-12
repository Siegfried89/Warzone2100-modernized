#!/usr/bin/env python3
# Rock-Raiders-Baukasten (Collapse Protocol, Wunsch 07.12. 17:47 "Tiefenbasen ... Diesen Look und diese Farben moechte ich. gerillte
# ChromeDrills, Laserdrills ... leuchtend gruene Cockpitscheiben ... braune Ueberrollbuegel ... Grau, dieses tuerkis, Dieses Gelb, dieses
# braun (nur fuer ueberollbuegel) dieses leuchtende Gruen (Scheiben), gelbschwarzen Sicherheitstreifen ... bei jedem Modell. Orientier dich
# an den Lego modellen. Ausserdem hast du ja klemmbausteinformen."):
# gemeinsame Grundformen und Materialien fuer die Gebaeude (rr_buildings_gen.py) und die Fahrzeuge (rr_vehicles_gen.py).
# Eigene Nachbauten ohne Noppen und ohne Marke - nur Farben, Proportionen und typische Formen (Schraegen, Gitter, Kaefige) nach den Bildern.
# AAA-Vorgaben: echte Geometrie mit Fasen und gebogenen Normalen, Fugen und Kleinteile in der Normalenkarte, eigene Farb-/Normalen-/
# Glanz-/Leuchtkarte je Modell, eingebackene Verdeckung (ao_bake.c, Strahlen gegen das Modell und den Boden), Glanz an Kanten/Chrom,
# weniger Glanz in der Verdeckung.
import math, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as ep   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
nrm = ep.nrm

# ---------------------------------------------------------------------------------------------------------------------------------
# Farben (Anzeigewerte) - nach den Bildern gemessen
# ---------------------------------------------------------------------------------------------------------------------------------
COL = {
    'lgrey': (160, 164, 168), 'dgrey': (92, 96, 100), 'teal': (0, 142, 146), 'yellow': (238, 196, 38), 'brown': (116, 58, 34),
    'black': (30, 31, 33), 'white': (224, 226, 224), 'red': (190, 30, 26), 'redplate': (168, 40, 30), 'green': (44, 140, 60),
    'teamc': (150, 154, 158), 'orange': (232, 120, 20),
}
ABS = ('lgrey', 'dgrey', 'teal', 'yellow', 'brown', 'black', 'white', 'red', 'redplate', 'green', 'teamc', 'orange')


# ---------------------------------------------------------------------------------------------------------------------------------
# Grundformen (alle Masse in Modell-Einheiten; y nach oben, vorn = -z)
# ---------------------------------------------------------------------------------------------------------------------------------
class RRPart(ep.Part):
    def __init__(self, name, stud):
        super().__init__(name)
        self.S = stud              # Noppenmass in Einheiten (Fugen, Streifen, Fasen richten sich danach)
        self.connectors = []


def box(p, mat, a, b, bevel=None, M=None, skip=(), flags=('brick',), edge_mat=None):
    """Kasten von Ecke a bis Ecke b (x, y, z), gefast"""
    a = np.asarray(a, float); b = np.asarray(b, float)
    lo, hi = np.minimum(a, b), np.maximum(a, b)
    size = hi - lo
    c = p.S * 0.12 if bevel is None else bevel
    M2 = ep.mul(M if M is not None else ep.M_id(), ep.M_t(*((lo + hi) / 2)))
    ep.cbox(p, mat, tuple(size), c, M2, edge_mat=edge_mat, skip=skip, flags=flags)


def prism(p, mat, prof, x0, x1, M=None, flags=('brick',), side_mat=None, smooth=False, side_flags=None):
    """Profil [(z, y)] laengs x von x0 bis x1 (Schraegen, Keile, Daecher); side_flags: Kennzeichen der Laengsflaechen (Vorgabe 'edge')"""
    M2 = ep.mul(M if M is not None else ep.M_id(), ep.M_t((x0 + x1) / 2, 0, 0), ep.M_ry(math.pi / 2))
    # extrude: Profil in xy der lokalen Ebene, Dicke entlang z -> nach M_ry(90) liegt lokales z auf Modell -x, lokales x auf Modell +z
    poly = [(z, y) for (z, y) in prof]
    sf = side_flags if side_flags is not None else (('edge',) if not smooth else ())
    ep.extrude(p, side_mat or mat, poly, abs(x1 - x0), M2, side_mat=mat, flags=flags, side_flags=sf, smooth_sides=smooth)


def cyl(p, mat, c, r, h, axis='y', sides=16, M=None, flags=(), r2=None, bevel=None):
    """Zylinder (Mitte unten c) entlang axis, optional kegelig (r2 oben), mit kleiner Fase"""
    r2 = r if r2 is None else r2
    bv = min(p.S * 0.06, r * 0.2, h * 0.2) if bevel is None else bevel
    prof = [(0, 0), (0, r - bv), (bv * 0.3, r), (h - bv * 0.3, r2), (h, r2 - bv), (h, 0)]
    R = {'y': ep.M_id(), 'x': ep.M_rz(-math.pi / 2), 'z': ep.M_rx(math.pi / 2), '-z': ep.M_rx(-math.pi / 2), '-x': ep.M_rz(math.pi / 2)}[axis]
    M2 = ep.mul(M if M is not None else ep.M_id(), ep.M_t(*c), R)
    ep.lathe(p, mat, prof, sides, M2, flags=flags, sharp=50.0, close_ends=False)


def lathe(p, mat, prof, c, axis='y', sides=20, M=None, flags=(), sharp=40.0, band_mats=None, facet=False, close_ends=False):
    R = {'y': ep.M_id(), 'x': ep.M_rz(-math.pi / 2), 'z': ep.M_rx(math.pi / 2), '-z': ep.M_rx(-math.pi / 2), '-x': ep.M_rz(math.pi / 2),
         '-y': ep.M_rx(math.pi)}[axis]
    M2 = ep.mul(M if M is not None else ep.M_id(), ep.M_t(*c), R)
    ep.lathe(p, mat, prof, sides, M2, flags=flags, sharp=sharp, band_mats=band_mats, facet=facet, close_ends=close_ends)


def bar(p, mat, a, b, r, sides=8, flags=()):
    ep.tube(p, mat, [a, b], r, sides, flags=flags)


def poly_tube(p, mat, pts, r, sides=8, flags=(), round_corners=True):
    """Rohr ueber mehrere Punkte; an den Ecken kleine Rundung (Kaefige, Gelaender, Schlaeuche)"""
    pts = [np.asarray(q, float) for q in pts]
    if round_corners and len(pts) > 2:
        out = [pts[0]]
        for i in range(1, len(pts) - 1):
            a, b, c = pts[i - 1], pts[i], pts[i + 1]
            d1, d2 = nrm(b - a), nrm(c - b)
            k = min(r * 1.6, np.linalg.norm(b - a) * 0.3, np.linalg.norm(c - b) * 0.3)
            out += [b - d1 * k, b + (nrm(d1 + d2) * 0.0) - d1 * k * 0.25 + d2 * k * 0.25, b + d2 * k]
        out.append(pts[-1])
        pts = out
    ep.tube(p, mat, pts, r, sides, flags=flags)


def drill(p, c, length, r, axis='-z', turns=7, M=None, sides=20):
    """gerillter Chrom-Bohrer (Kegel aus Ringen mit scharfen Kanten), Spitze in Achsrichtung"""
    prof = [(0.0, 0.0), (0.0, r * 0.55)]
    n = turns
    for i in range(n):
        y0 = length * 0.08 + (length * 0.82) * i / n
        y1 = length * 0.08 + (length * 0.82) * (i + 1) / n
        rr = r * (1.0 - 0.82 * i / n)
        prof += [(y0, rr * 0.62), (y0 + (y1 - y0) * 0.15, rr), (y1, rr * 0.6)]
    prof += [(length * 0.92, r * 0.1), (length, 0.0)]
    lathe(p, 'chrome', prof, c, axis=axis, sides=sides, M=M, sharp=30.0)


def dish(p, mat, c, r, depth, axis='y', sides=20, M=None, inner_mat=None):
    """Schuessel (Parabel), aussen mat, innen inner_mat"""
    prof_o = [(depth * (k / 6.0) ** 2, r * k / 6.0) for k in range(7)]
    lathe(p, mat, [(y, rr) for (y, rr) in prof_o], c, axis=axis, sides=sides, M=M)
    t = 0.06 * p.S
    prof_i = [(depth * (k / 6.0) ** 2 + t, r * k / 6.0 * 0.96) for k in range(6, -1, -1)]
    lathe(p, inner_mat or mat, prof_i, c, axis=axis, sides=sides, M=M)
    lathe(p, mat, [(depth, r), (depth + t, r * 0.96)], c, axis=axis, sides=sides, M=M)   # Rand


def crystal(p, mat, c, r, h, tilt=0.0, yaw=0.0, sides=6):
    """Kristall: Sechskant mit Spitze"""
    prof = [(0.0, 0.0), (0.0, r * 0.8), (h * 0.08, r), (h * 0.72, r * 0.92), (h, 0.0)]
    M = ep.mul(ep.M_t(*c), ep.M_ry(yaw), ep.M_rz(tilt))
    ep.lathe(p, mat, prof, sides, M, sharp=20.0, facet=True, close_ends=False)


def ladder(p, mat, base, height, width, axis_x=True, rung=None, r=None):
    """Leiter: zwei Holme + Sprossen (senkrecht), base = Mitte unten"""
    S = p.S
    r = S * 0.12 if r is None else r
    rung = S * 0.9 if rung is None else rung
    bx, by, bz = base
    dx = np.array([1.0, 0, 0]) if axis_x else np.array([0, 0, 1.0])
    L = bx - dx[0] * width / 2, by, bz - dx[2] * width / 2
    R = bx + dx[0] * width / 2, by, bz + dx[2] * width / 2
    for q in (L, R):
        bar(p, mat, q, (q[0], q[1] + height, q[2]), r * 1.3, 6)
    y = by + rung * 0.6
    while y < by + height - rung * 0.3:
        bar(p, mat, (L[0], y, L[2]), (R[0], y, R[2]), r, 6)
        y += rung


def railing(p, mat, pts, height, post_every=None, r=None):
    """Gelaender entlang einer Polylinie (Boden y aus den Punkten)"""
    S = p.S
    r = S * 0.11 if r is None else r
    post_every = S * 2.5 if post_every is None else post_every
    pts = [np.asarray(q, float) for q in pts]
    top = [q + np.array([0, height, 0]) for q in pts]
    mid = [q + np.array([0, height * 0.5, 0]) for q in pts]
    poly_tube(p, mat, top, r, 6)
    poly_tube(p, mat, mid, r * 0.8, 6)
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        L = np.linalg.norm(b - a)
        n = max(1, int(round(L / post_every)))
        for k in range(n + (1 if i == len(pts) - 2 else 0)):
            q = a + (b - a) * (k / n)
            bar(p, mat, q, q + np.array([0, height, 0]), r * 1.15, 6)


def plate_with(p, mat, a, b, flags=()):
    """flache Platte (Schild, Streifen), ohne Fugen"""
    box(p, mat, a, b, bevel=p.S * 0.04, flags=flags)


def light(p, c, r, kind='glass', h=None):
    """Lampe: kleiner Kegelstumpf (Transparentteil)"""
    h = r * 1.6 if h is None else h
    cyl(p, kind, c, r, h, r2=r * 0.72, sides=10)


def connector(p, x, y, z):
    p.connectors.append((x, y, z))


# ---------------------------------------------------------------------------------------------------------------------------------
# Verdeckung ueber ao_bake.c
# ---------------------------------------------------------------------------------------------------------------------------------
_AO_BIN = None


def ao_binary():
    global _AO_BIN
    if _AO_BIN is None:
        out = os.path.join(tempfile.gettempdir(), 'collapse_ao_bake')
        src = os.path.join(HERE, 'ao_bake.c')
        if not os.path.exists(out) or os.path.getmtime(out) < os.path.getmtime(src):
            subprocess.check_call(['gcc', '-O3', '-march=native', '-ffast-math', '-o', out, src, '-lm'])
        _AO_BIN = out
    return _AO_BIN


def bake_ao(part, buf, maxd, stride=2, dirs=48, ground=0.0):
    S = ep.ATLAS
    cmask = buf.chart >= 0
    ys, xs = np.nonzero(cmask)
    sel = (ys % stride == stride // 2) & (xs % stride == stride // 2)
    ys, xs = ys[sel], xs[sel]
    P = buf.pos[ys, xs]; N = buf.nrm[ys, xs]
    T = np.array([[v[0] for v in t] for ch in part.charts for t in ch.tris], np.float32).reshape(-1, 9)
    with tempfile.TemporaryDirectory() as td:
        ft, fs, fo = (os.path.join(td, n) for n in ('t.f32', 's.f32', 'o.f32'))
        T.tofile(ft)
        np.concatenate([P, N], 1).astype(np.float32).tofile(fs)
        subprocess.check_call([ao_binary(), ft, fs, fo, '%g' % maxd, str(dirs), 'nan' if ground is None else '%g' % ground])
        ao = np.fromfile(fo, np.float32)
    full = np.full(cmask.shape, np.nan)
    full[ys, xs] = ao
    known = ~np.isnan(full)
    idx = ndimage.distance_transform_edt(~known, return_distances=False, return_indices=True)
    filled = full[idx[0], idx[1]]
    # nur innerhalb derselben Insel glaetten (keine Verdeckung ueber Inselgrenzen)
    sm = ndimage.gaussian_filter(filled, 1.2)
    return np.clip(sm, 0, 1)


# ---------------------------------------------------------------------------------------------------------------------------------
# Materialien
# ---------------------------------------------------------------------------------------------------------------------------------
def chevrons(xn, yn, k=1):
    """schwarze Doppelpfeile (nach unten) auf gelbem Schild; xn, yn 0..1"""
    m = np.zeros_like(xn, dtype=bool)
    for c in ([0.5] if k == 1 else [0.28, 0.72]):
        d = np.abs(xn - c)
        for y0 in (0.30, 0.62):
            yy = y0 + d * 0.9
            m |= (np.abs(yn - yy) < 0.075) & (d < (0.34 if k == 1 else 0.2))
    return m


def shade(buf, ao, part):
    S = ep.ATLAS
    st = part.S
    col = np.zeros((S, S, 3)); hgt = np.zeros((S, S)); spc = np.zeros((S, S)); tcm = np.zeros((S, S)); glw = np.zeros((S, S, 3))
    for gid, (pp, ch) in enumerate(buf.charts):
        m = buf.chart == gid
        if not m.any():
            continue
        cu, cv = buf.cu[m], buf.cv[m]
        pos = buf.pos[m]
        nr = buf.nrm[m]; nr = nr / (np.linalg.norm(nr, axis=1, keepdims=True) + 1e-9)
        uvs = np.array([v[2] for t in ch.tris for v in t]); mn = uvs.min(0); mx = uvs.max(0)
        w, h = np.maximum(mx - mn, 1e-3)
        lu, lv = cu - mn[0], cv - mn[1]
        xn, yn = lu / w, lv / h
        seed = (gid * 7919 + 13) % 100000
        n1 = ep.fbm(cu / st * 0.6, cv / st * 0.6, seed, 4) - 0.5
        n2 = ep.fbm(cu / st * 4.0, cv / st * 4.0, seed + 3, 3) - 0.5
        edge = 'edge' in ch.flags
        mat = ch.mat
        n_ = len(cu)
        C = np.zeros((n_, 3)); Hh = np.zeros(n_); Sp = np.zeros(n_); Tc = np.zeros(n_); G = np.zeros((n_, 3))
        grime = np.clip(1.0 - pos[:, 1] / (st * 2.5), 0, 1) * 0.16                   # Staub unten
        if mat in ABS:
            base = np.array(COL[mat], float)
            C = base[None] * (1 + 0.035 * n1[:, None] + 0.012 * n2[:, None])
            Sp = 120 + 18 * n2
            if edge:
                C = C * 1.07 + 6
                Sp = Sp + 70
            Hh = 0.0015 * st * n2
            if 'brick' in ch.flags and not edge:
                # Steinfugen: waagerecht alle 1,2 Noppen (Steinhoehe), senkrecht im Verband versetzt
                vert = np.abs(nr[:, 1]) < 0.55
                yb = pos[:, 1] / (st * 1.2)
                course = np.floor(yb)
                dy = np.abs(yb - np.round(yb)) * st * 1.2
                horiz = np.where(np.abs(nr[:, 0]) > np.abs(nr[:, 2]), pos[:, 2], pos[:, 0])
                xb = (horiz / (st * 4.0) + 0.5 * (course % 2))
                dx = np.abs(xb - np.round(xb)) * st * 4.0
                gw = max(st * 0.05, 1.3 / max(part.texel, 1e-3))      # mindestens gut ein Texel breit (kein Flimmern)
                g = np.clip(1 - dy / gw, 0, 1) + np.clip(1 - dx / gw, 0, 1) * 0.8
                g = np.clip(g, 0, 1) * vert
                Hh = Hh - 0.05 * st * g
                C = C * (1 - 0.22 * g[:, None])
                Sp = Sp - 50 * g
            if 'rivets' in ch.flags and not edge:
                # (Nutzer 10.12. 22:26 "genietete Platten wie beim Scav-Trike"): Blechplatten mit Fugen, entlang der Fugen Nietreihen
                P = max(st * 3.2, 14.0)
                pu, pv = lu % P, lv % P
                ds = np.minimum(np.minimum(pu, P - pu), np.minimum(pv, P - pv))
                gw = max(st * 0.06, 1.3 / max(part.texel, 1e-3))
                seam = np.clip(1 - ds / gw, 0, 1)
                inset, sp_, rr_ = max(st * 0.42, 1.7), max(st * 0.8, 3.6), max(st * 0.16, 1.05)
                # naechster Niet: an den vier Raendern der Platte, entlang des Randes alle sp_
                du = np.minimum(np.abs(pu - inset), np.abs(pu - (P - inset)))
                dv = np.minimum(np.abs(pv - inset), np.abs(pv - (P - inset)))
                au = np.abs((pv % sp_) - sp_ / 2)
                av = np.abs((pu % sp_) - sp_ / 2)
                r = np.minimum(np.hypot(du, au), np.hypot(dv, av))
                riv = np.clip(1 - r / rr_, 0, 1)
                bump = np.sqrt(riv)
                Hh = Hh - 0.05 * st * seam + 0.06 * st * bump
                C = C * (1 - 0.28 * seam[:, None]) * (1 + 0.10 * bump[:, None]) * (1 - 0.18 * ((riv > 0) & (riv < 0.3))[:, None])
                Sp = Sp + 60 * bump - 40 * seam
            if mat == 'teamc':
                Tc = np.full(n_, 230.0)
            C = C * (1 - grime[:, None]) + 50 * grime[:, None]
        elif mat in ('gunmetal', 'gunplate', 'uefplate'):
            # (11.12. Spinnenbeine nach Supreme-Commander-Cybran-Art, eigene Textur): dunkles, leicht blaeuliches Panzermetall mit
            # schraegen Plattenfugen (eckig, technisch), Kantenabrieb (helles Metall an den Kanten), feine Kratzer, Schmutz nach unten
            base = {'gunmetal': np.array([[54.0, 57, 64]]), 'gunplate': np.array([[92.0, 96, 106]]),
                    'uefplate': np.array([[124.0, 130, 126]])}[mat]   # uefplate: helles Militaergrau (UEF-Art), Fugen gerade
            P = max(st * 4.5, 16.0)
            sk = 0.0 if mat == 'uefplate' else 1.0
            a1 = (lu + 0.35 * sk * lv) / P; a2 = (lv - 0.20 * sk * lu) / (P * 0.75)
            d1 = np.abs(a1 - np.round(a1)) * P; d2 = np.abs(a2 - np.round(a2)) * P * 0.75
            gw = max(st * 0.06, 1.3 / max(part.texel, 1e-3))
            seam = np.clip(1 - np.minimum(d1, d2) / gw, 0, 1)
            scr = np.clip((ep.fbm(cu / st * 0.4, cv / st * 9.0, seed + 5, 3) - 0.68) * 5, 0, 1)
            C = base * (1 + 0.06 * n1[:, None] + 0.025 * n2[:, None]) * (1 - 0.35 * seam[:, None]) + 30 * scr[:, None]
            Hh = -0.05 * st * seam + 0.002 * st * n2
            Sp = 150 + 25 * n2 - 70 * seam + 60 * scr
            if edge:
                C = C * 1.15 + 22
                Sp = Sp + 70
            C = C * (1 - grime[:, None]) + 30 * grime[:, None]
        elif mat == 'hazard':
            t = (lu + lv) / (st * 1.0)
            k = np.floor(t) % 2
            sm = np.clip(np.abs(t - np.round(t)) / 0.04, 0, 1)
            C = np.where((k == 0)[:, None], np.array([[238.0, 196, 38]]), np.array([[28.0, 28, 30]]))
            C = C * (1 + 0.03 * n1[:, None])
            Sp = 140 + 20 * n2 + (60 if edge else 0)
            Hh = 0.002 * st * n2
        elif mat in ('arrows', 'arrows2'):
            mk = chevrons(xn, 1 - yn, 1 if mat == 'arrows' else 2)
            C = np.where(mk[:, None], np.array([[26.0, 26, 28]]), np.array([[238.0, 196, 38]]))
            Sp = 140 + (60 if edge else 0) + 0 * n2
        elif mat == 'grille':
            k = (lv / (st * 0.45)) % 1.0
            slot = np.clip(1 - np.abs(k - 0.5) / 0.22, 0, 1)
            fr = (np.minimum(np.minimum(lu, w - lu), np.minimum(lv, h - lv)) > st * 0.25)
            slot = slot * fr
            C = np.array([[70.0, 73, 76]]) * (1 - 0.65 * slot[:, None])
            Hh = -0.06 * st * slot
            Sp = 90 - 60 * slot
        elif mat == 'panel':
            # Steuerpult: schwarze Flaeche, Bildschirm (gruen), Knopfreihen rot/gelb/gruen
            C = np.repeat(np.array([[24.0, 25, 27]]), n_, 0)
            Sp = 170 + 0 * n2
            scr = (xn > 0.12) & (xn < 0.55) & (yn > 0.5) & (yn < 0.86)
            gx, gy = np.floor(xn * 9), np.floor(yn * 6)
            bx, by = (xn * 9) % 1, (yn * 6) % 1
            btn = (np.abs(bx - 0.5) < 0.28) & (np.abs(by - 0.5) < 0.24) & ~scr & (yn < 0.45)
            hsh = ep.hash2(gx.astype(np.int64), gy.astype(np.int64), seed)
            colb = np.where((hsh < 0.33)[:, None], np.array([[220.0, 40, 30]]), np.where((hsh < 0.66)[:, None], np.array([[240.0, 200, 40]]), np.array([[60.0, 220, 70]])))
            C = np.where(btn[:, None], colb, C)
            C = np.where(scr[:, None], np.array([[60.0, 160, 70]]), C)
            G = np.where(btn[:, None], colb * 0.6, 0.0) + np.where(scr[:, None], np.array([[50.0, 200, 60]]) * (0.7 + 0.3 * ((lv / (st * 0.12)) % 1.0 > 0.5))[:, None], 0.0)
            Hh = 0.04 * st * btn
        elif mat == 'solar':
            # (12.12. Raumstationen) Solarzellen: dunkelblaue Zellen hinter Glas, silberne Leiterbahnen im Raster, leichter Schimmer
            cu_ = lu / (st * 0.55); cv_ = lv / (st * 0.55)
            gl = np.clip(1 - np.minimum(np.abs(cu_ - np.round(cu_)), np.abs(cv_ - np.round(cv_))) / 0.07, 0, 1)
            cell = ep.hash2(np.floor(cu_).astype(np.int64), np.floor(cv_).astype(np.int64), seed + 11)
            C = np.array([[16.0, 28, 66]]) * (0.85 + 0.3 * cell[:, None] + 0.05 * n1[:, None]) * (1 - gl[:, None]) + np.array([[150.0, 155, 165]]) * gl[:, None]
            Sp = 215 - 80 * gl + 0 * n1
            Hh = -0.01 * st * gl
        elif mat == 'windows':
            # (12.12. Raumstationen) Rumpfband mit Fensterreihen: dunkles Metall, kleine beleuchtete Fenster (warmweiss/blau, manche dunkel)
            fu = lu / (st * 0.9); fv = lv / (st * 1.5)
            bx, by = fu % 1.0, fv % 1.0
            win = (np.abs(bx - 0.5) < 0.24) & (np.abs(by - 0.5) < 0.2)
            hsh = ep.hash2(np.floor(fu).astype(np.int64), np.floor(fv).astype(np.int64), seed + 13)
            lit = win & (hsh < 0.72)
            wc = np.where((hsh < 0.45)[:, None], np.array([[255.0, 226, 170]]), np.array([[150.0, 200, 255]]))
            C = np.array([[62.0, 66, 74]]) * (1 + 0.05 * n1[:, None])
            C = np.where(win[:, None], np.array([[20.0, 22, 26]]), C)
            C = np.where(lit[:, None], wc, C)
            G = np.where(lit[:, None], wc * 0.85, 0.0)
            Sp = 120 + 100 * win + 0 * n1
            Hh = -0.02 * st * win
        elif mat in ('glass', 'crystal'):
            # leuchtend gruenes Transparentteil (Scheiben, Kristalle)
            lim = np.array([150.0, 250.0, 40.0]) if mat == 'glass' else np.array([120.0, 255.0, 70.0])
            fres = np.clip(1 - np.abs(nr[:, 1]), 0, 1)
            C = lim[None] * (0.82 + 0.18 * fres[:, None] + 0.06 * n1[:, None])
            G = lim[None] * ((0.55 if mat == 'glass' else 0.85) + 0.15 * n1[:, None])
            Sp = 240 + 0 * n1
            if edge:
                C = C * 1.1
        elif mat in ('lamp_red', 'lamp_orange', 'lamp_white', 'lamp_blue'):
            c3 = {'lamp_red': (255.0, 60, 40), 'lamp_orange': (255.0, 140, 30), 'lamp_white': (255.0, 250, 230), 'lamp_blue': (90.0, 170, 255)}[mat]
            C = np.repeat(np.array([c3]), n_, 0)
            G = C * 0.9
            Sp = 250 + 0 * n1
        elif mat == 'chrome':
            # Spiegelchrom: Umgebung als Verlauf ueber die Normale (oben hell, Horizont dunkel, unten Boden)
            ny = nr[:, 1]
            env = np.where(ny > 0, 170 + 85 * np.clip(ny, 0, 1) ** 0.6, 120 + 70 * ny)
            band = np.clip(1 - np.abs(ny + 0.05) / 0.18, 0, 1)
            env = env - 70 * band
            scr = np.clip((ep.fbm(cu / st * 0.5, cv / st * 14.0, seed + 6, 2) - 0.7) * 6, 0, 1)
            C = np.stack([env * 0.97, env * 0.99, env * 1.03], -1) - scr[:, None] * 25
            Sp = 255 - 30 * scr
            Hh = -0.002 * st * scr
        elif mat == 'steel':
            brush = ep.fbm(cu / st * 0.6, cv / st * 14.0, seed + 2, 3) - 0.5
            C = np.array([[120.0, 124, 130]]) + (20 * brush + 8 * n1)[:, None]
            Sp = 180 + 40 * brush + (50 if edge else 0)
        elif mat == 'deck':
            # (Vorbild ref/1112_0357/fabrik_supcom_*.png) SupCom-Fabrikdeck: dunkle blaugraue Bodenplatten in einem Raster, helle Fugen-
            # rahmen, feines Riffelblech, Gebrauchsspuren; Raster in Weltlage (nahtlos ueber alle Flaechen)
            q = st * 9.0
            fx = np.abs(pos[:, 0] / q - np.round(pos[:, 0] / q)) * q
            fz = np.abs(pos[:, 2] / q - np.round(pos[:, 2] / q)) * q
            gw = max(st * 0.22, 1.5 / max(part.texel, 1e-3))
            frame = np.clip(1 - np.minimum(fx, fz) / gw, 0, 1) * (nr[:, 1] > 0.7)
            inner = np.clip(1 - np.abs(np.minimum(fx, fz) - gw * 2.2) / (gw * 0.6), 0, 1) * (nr[:, 1] > 0.7)
            # Riffelblech: feine schraege Rauten (weich, kein Schachbrett)
            d1 = np.sin((pos[:, 0] + pos[:, 2]) / (st * 0.35)); d2 = np.sin((pos[:, 0] - pos[:, 2]) / (st * 0.35))
            tread = np.clip(d1 * d2, 0, 1) ** 2 * (nr[:, 1] > 0.7)
            C = np.array([[60.0, 65, 76]]) * (1 + 0.07 * n1[:, None] + 0.03 * n2[:, None] + 0.05 * tread[:, None])
            C = C * (1 - 0.30 * inner[:, None]) * (1 - 0.45 * frame[:, None]) + np.array([[118.0, 124, 134]]) * frame[:, None] * 0.45
            Hh = 0.04 * st * frame - 0.03 * st * inner + 0.004 * st * tread
            Sp = 120 + 60 * frame + 25 * tread + (50 if edge else 0)
            C = C * (1 - grime[:, None]) + 40 * grime[:, None]
        elif mat == 'ribbed':
            # Rampenplatten mit Rippen in Fahrtrichtung (u laeuft die Rampe hinunter), Plattenstoesse quer
            P = st * 2.2
            k = (lv / P) % 1.0
            rib = np.clip(1 - np.abs(k - 0.5) / 0.18, 0, 1) ** 0.6
            Q = st * 12.0
            jt = np.clip(1 - np.minimum(lu % Q, Q - (lu % Q)) / max(st * 0.15, 1.3 / max(part.texel, 1e-3)), 0, 1)
            C = np.array([[70.0, 75, 86]]) * (1 + 0.05 * n1[:, None]) * (1 + 0.22 * rib[:, None]) * (1 - 0.3 * jt[:, None])
            Hh = 0.06 * st * rib - 0.04 * st * jt
            Sp = 110 + 90 * rib - 40 * jt
            C = C * (1 - grime[:, None]) + 40 * grime[:, None]
        elif mat == 'rubber':
            # Reifen: Profilbloecke quer zur Laufrichtung (u = Umfang)
            k = (lu / (st * 0.55)) % 1.0
            blk = np.clip(1 - np.abs(k - 0.5) / 0.3, 0, 1) ** 0.5
            C = np.array([[30.0, 30, 32]]) + (6 * blk + 3 * n2)[:, None]
            Hh = 0.06 * st * blk
            Sp = 40 + 25 * blk
        elif mat == 'track':
            k = (lv / (st * 0.5)) % 1.0
            blk = np.clip(1 - np.abs(k - 0.5) / 0.32, 0, 1) ** 0.5
            C = np.array([[34.0, 34, 36]]) + (10 * blk + 3 * n2)[:, None]
            Hh = 0.05 * st * blk
            Sp = 60 + 40 * blk
        elif mat == 'baseplate':
            # graue Bodenplatte: Plattenfugen alle 4 Noppen, leicht abgenutzt
            q = st * 4.0
            dx = np.abs(pos[:, 0] / q - np.round(pos[:, 0] / q)) * q
            dz = np.abs(pos[:, 2] / q - np.round(pos[:, 2] / q)) * q
            g = np.clip(1 - np.minimum(dx, dz) / max(st * 0.06, 1.3 / max(part.texel, 1e-3)), 0, 1) * (nr[:, 1] > 0.7)
            C = np.array([[132.0, 136, 140]]) * (1 + 0.05 * n1[:, None]) * (1 - 0.25 * g[:, None])
            C = C * (1 - 0.6 * grime[:, None]) + 40 * grime[:, None] * 0.6
            Hh = -0.04 * st * g + 0.002 * st * n2
            Sp = 110 + 20 * n2 - 60 * g + (50 if edge else 0)
        elif mat in ('scavyellow', 'scavdark'):
            # (Nutzer 10.12. 22:26 Monster Truck "das typische helle Scavenger Gelb. Und die genieteten Platten wie auf der scav Trike
            # Textur"): lackiertes Blech, verwittert - Plattenfugen mit Nietreihen, abgeplatzter Lack (blankes Metall), Rostlaeufer
            # unter Nieten und Kanten, Schmutz nach unten. Eigene Textur nach dem Vorbild (nichts uebernommen).
            base = np.array([[206.0, 164, 44]]) if mat == 'scavyellow' else np.array([[74.0, 72, 68]])
            P = max(st * 3.0, 12.0)
            pu, pv = lu % P, lv % P
            ds = np.minimum(np.minimum(pu, P - pu), np.minimum(pv, P - pv))
            gw = max(st * 0.06, 1.3 / max(part.texel, 1e-3))
            seam = np.clip(1 - ds / gw, 0, 1)
            inset, sp_, rr_ = max(st * 0.38, 1.6), max(st * 0.75, 3.2), max(st * 0.15, 1.0)
            du = np.minimum(np.abs(pu - inset), np.abs(pu - (P - inset)))
            dv = np.minimum(np.abs(pv - inset), np.abs(pv - (P - inset)))
            au = np.abs((pv % sp_) - sp_ / 2); av = np.abs((pu % sp_) - sp_ / 2)
            r = np.minimum(np.hypot(du, au), np.hypot(dv, av))
            riv = np.clip(1 - r / rr_, 0, 1); bump = np.sqrt(riv)
            chip = np.clip((ep.fbm(cu / st * 2.6, cv / st * 2.6, seed + 9, 4) - 0.70) / 0.05, 0, 1)        # abgeplatzter Lack
            rustn = ep.fbm(cu / st * 0.9, cv / st * 3.5, seed + 21, 4)
            streak = np.clip((rustn - 0.60) / 0.12, 0, 1) * np.clip(1 - np.minimum(dv, du) / (st * 1.2), 0, 1)   # Rost an Nieten/Kanten
            C = base * (1 + 0.07 * n1[:, None] + 0.04 * n2[:, None])
            C = C * (1 - chip[:, None]) + np.array([[150.0, 148, 142]]) * chip[:, None] * (0.85 + 0.15 * n2[:, None])
            C = C * (1 - 0.4 * streak[:, None]) + np.array([[112.0, 58, 26]]) * 0.4 * streak[:, None]
            C = C * (1 - 0.30 * seam[:, None]) * (1 + 0.10 * bump[:, None])
            C = C * (1 - grime[:, None] * 1.6) + 46 * grime[:, None] * 1.6
            Hh = -0.05 * st * seam + 0.07 * st * bump - 0.01 * st * chip
            Sp = 70 + 30 * n2 + 120 * chip + 70 * bump - 50 * streak - 40 * seam + (60 if edge else 0)
        elif mat == 'rustpipe':
            # Rohrrahmen wie beim Scav-Trike: hellgraues Stahlrohr, Rostflecken und -laeufer, blank gescheuerte Stellen
            rn = ep.fbm(cu / st * 1.2, cv / st * 1.2, seed + 5, 4)
            rust = np.clip((rn - 0.58) / 0.14, 0, 1)
            C = np.array([[168.0, 166, 160]]) * (1 + 0.06 * n1[:, None])
            C = C * (1 - 0.75 * rust[:, None]) + np.array([[126.0, 70, 36]]) * 0.75 * rust[:, None]
            C = C * (1 - grime[:, None] * 1.5) + 40 * grime[:, None] * 1.5
            Hh = 0.01 * st * rust
            Sp = 150 + 40 * n2 - 110 * rust + (60 if edge else 0)
        elif mat in ('biotank', 'biohazard'):
            # (Nutzer 11.12. 03:54 Biowaffe wie in Red Alert 2): olivgruen lackiertes Fass, abgeplatzter Lack, Rostlaeufer; 'biohazard' mit
            # leuchtend giftgruenem Biogefahr-Zeichen in der Mitte der Flaeche (drei Sicheln + Ring), leicht selbstleuchtend
            rn = ep.fbm(cu / st * 1.1, cv / st * 1.1, seed + 9, 4)
            chip = np.clip((rn - 0.63) / 0.1, 0, 1)
            C = np.array([[78.0, 92, 52]]) * (1 + 0.06 * n1[:, None] + 0.02 * n2[:, None])
            C = C * (1 - 0.6 * chip[:, None]) + np.array([[110.0, 70, 40]]) * 0.6 * chip[:, None]
            C = C * (1 - grime[:, None] * 1.4) + 36 * grime[:, None] * 1.4
            Sp = 110 + 25 * n2 - 60 * chip + (50 if edge else 0)
            Hh = 0.006 * st * chip
            G = np.repeat(np.array([[9.0, 26, 5]]), n_, 0) * (1 - chip[:, None])   # ganz leicht giftgruen selbstleuchtend
            if mat == 'biohazard':
                asp = w / max(h, 1e-3)
                px, py = (xn - 0.5) * asp, (yn - 0.5)
                R = 0.30
                r0 = np.hypot(px, py)
                sym = np.zeros(n_, bool)
                for a in (math.pi / 2, math.pi / 2 + 2 * math.pi / 3, math.pi / 2 + 4 * math.pi / 3):
                    cx, cy = math.cos(a) * R * 0.45, math.sin(a) * R * 0.45
                    ox, oy = math.cos(a) * R * 0.62, math.sin(a) * R * 0.62
                    d1 = np.hypot(px - cx, py - cy); d2 = np.hypot(px - ox, py - oy)
                    sym |= (d1 < R * 0.55) & (d2 > R * 0.36)
                ring = np.abs(r0 - R * 0.42) < R * 0.07
                sym = (sym | ring) & (r0 > R * 0.11)
                C = np.where(sym[:, None], np.array([[150.0, 255, 40]]), C)
                G = np.where(sym[:, None], np.array([[70.0, 210, 30]]), 0.0)
                Sp = np.where(sym, 180.0, Sp)
        elif mat == 'bioglow':
            # leuchtende Sichtstreifen / Duese: giftgruener Schleim hinter Glas
            fres = np.clip(1 - np.abs(nr[:, 1]), 0, 1)
            C = np.array([[110.0, 240, 40]]) * (0.85 + 0.15 * fres[:, None] + 0.08 * n1[:, None])
            G = np.array([[60.0, 200, 25]]) * (0.75 + 0.25 * n1[:, None])
            Sp = 245 + 0 * n1
        elif mat == 'darkglass':
            # dunkle, stark spiegelnde Scheibe (gleichmaessig, leichter Verlauf)
            C = np.array([[16.0, 19, 25]]) * (0.9 + 0.15 * yn[:, None])
            Sp = 235 + 0 * n2
        elif mat == 'monstertire':
            # grobstolliger Monsterreifen: Bloecke versetzt in zwei Reihen (u = Umfang, v = Breite)
            k1 = (lu / (st * 1.3)) % 1.0
            row = (lv / max(h, 1e-3)) > 0.5
            k2 = (k1 + np.where(row, 0.5, 0.0)) % 1.0
            blk = (np.clip(1 - np.abs(k2 - 0.5) / 0.28, 0, 1) ** 0.4) * (np.abs(lv / max(h, 1e-3) - 0.5) > 0.04)
            C = np.array([[28.0, 27, 26]]) + (9 * blk + 4 * n2)[:, None]
            C = C * (1 - grime[:, None]) + 60 * grime[:, None]
            Hh = 0.12 * st * blk
            Sp = 35 + 25 * blk
        elif mat == 'wood':
            # braunes "Holzgitter" (Rock-Raiders-Laserturm): Plastik mit leichter Maserung
            gr = np.sin(cv / st * 9.0 + 3 * n1) * 0.5 + 0.5
            C = np.array([[118.0, 60, 36]]) * (0.92 + 0.12 * gr[:, None])
            Sp = 110 + 30 * gr + (60 if edge else 0)
            Hh = 0.004 * st * gr
        elif mat in ('tlink', 'tlinkin', 'tlinkside'):
            # (Wunsch 11.12. 03:54 Kettenvarianten, AAA) Kettenglieder: u quer (Breite bzw. Dicke), v laengs der Kette; Periode = ein Glied
            # (part.link_period, so gewaehlt, dass die Kette ganzzahlig viele Glieder hat - Textur-Animation laeuft ohne Naht)
            P = getattr(part, 'link_period', st * 0.5)
            k = (lv / P) % 1.0
            gap = np.clip(1 - np.minimum(k, 1 - k) / 0.07, 0, 1)                      # Fuge zwischen den Gliedern
            dust = np.clip(ep.fbm(cu / st * 1.2, cv / st * 1.2, seed + 9, 3) - 0.35, 0, 1)
            if mat == 'tlink':
                # Laufflaeche: Platte mit erhabenem Greifsteg quer ueber die Breite, Bolzenkoepfe an beiden Enden
                bar_ = np.clip(1 - np.abs(k - 0.5) / 0.16, 0, 1) ** 0.5
                barE = np.clip((np.abs(k - 0.5) - 0.11) / 0.05, 0, 1) * (bar_ > 0)    # Kante des Stegs (blank gelaufen)
                wn = np.clip(1 - np.minimum(lu, w - lu) / max(w * 0.1, 1e-3), 0, 1)
                ends = np.minimum(lu, w - lu)
                pin = np.clip(1 - np.hypot(ends - w * 0.07, (k - 0.2) * P) / max(P * 0.12, 1e-3), 0, 1)
                Hh = 0.22 * P * bar_ - 0.10 * P * gap + 0.06 * P * pin - 0.03 * P * wn
                C = np.array([[54.0, 52, 50]]) * (1 + 0.06 * n1[:, None] + 0.04 * n2[:, None])
                C = C * (1 - 0.55 * gap[:, None]) + np.array([[100.0, 97, 92]]) * (0.5 * bar_ * (1 - 0.6 * dust))[:, None]
                C = C + np.array([[40.0, 38, 34]]) * barE[:, None]
                C = C * (1 - 0.45 * dust[:, None]) + np.array([[92.0, 76, 58]]) * 0.45 * dust[:, None]   # Staub/Erde
                Sp = 55 + 85 * bar_ * (1 - dust) + 55 * barE - 40 * gap   # matt, nur die Stegkanten blank
            elif mat == 'tlinkin':
                # Innenseite: Fuehrungszaehne in der Mitte, blank gelaufene Laufbahnen der Rollen
                mid = np.abs(lu - w / 2)
                horn = np.clip(1 - mid / (w * 0.09), 0, 1) * np.clip(1 - np.abs(k - 0.5) / 0.3, 0, 1)
                track_ = np.clip(1 - np.abs(mid - w * 0.27) / (w * 0.11), 0, 1)
                Hh = 0.20 * P * horn - 0.08 * P * gap
                C = np.array([[46.0, 45, 44]]) * (1 + 0.05 * n1[:, None])
                C = C * (1 - 0.5 * gap[:, None]) + np.array([[70.0, 68, 64]]) * (0.6 * track_ + 0.5 * horn)[:, None]
                Sp = 60 + 140 * track_ + 60 * horn - 40 * gap
            else:
                # Seiten: Gliedenden mit Bolzen in der Mitte der Dicke
                rad = np.abs(lu - w / 2)
                pin = np.clip(1 - np.hypot(rad, (k - 0.5) * P) / max(min(w * 0.42, P * 0.2), 1e-3), 0, 1)
                Hh = 0.10 * P * pin ** 0.5 - 0.08 * P * gap
                C = np.array([[60.0, 58, 55]]) * (1 + 0.05 * n1[:, None]) * (1 - 0.5 * gap[:, None]) + np.array([[60.0, 58, 54]]) * pin[:, None]
                Sp = 80 + 120 * pin - 40 * gap
        else:
            C = np.array([[255.0, 0, 255]]) + 0 * cu[:, None]
        col[m] = C; hgt[m] = Hh; spc[m] = Sp; tcm[m] = Tc; glw[m] = G
    covered = buf.chart >= 0
    texel = part.texel
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * texel
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * texel
    same = (np.roll(buf.chart, -1, 1) == np.roll(buf.chart, 1, 1)) & covered
    gx = np.where(same, gx, 0.0)
    same = (np.roll(buf.chart, -1, 0) == np.roll(buf.chart, 1, 0)) & covered
    gy = np.where(same, gy, 0.0)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    # Verdeckung: Farbe dunkler (Leuchtteile weniger), Glanz in der Verdeckung zurueck
    glowing = glw.max(-1) > 1
    shadef = 0.30 + 0.70 * ao
    shadef = np.where(glowing, 0.75 + 0.25 * ao, shadef)
    col = col * shadef[..., None]
    spc = spc * (0.30 + 0.70 * ao)
    return col, nm, spc, tcm, glw


# ---------------------------------------------------------------------------------------------------------------------------------
# Ausgabe
# ---------------------------------------------------------------------------------------------------------------------------------
def write_pie(part, path, page, tc=True, glow=True):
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
            polys.append((ids, [v[1] for v in t], [(v[3][0] / ep.ATLAS, v[3][1] / ep.ATLAS) for v in t]))
    o = ['PIE 3', 'TYPE %d' % (10200 if tc else 200), 'TEXTURE 0 %s.png 0 0' % page, 'NORMALMAP 0 %s_nm.png' % page,
         'SPECULARMAP 0 %s_spec.png' % page, 'LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(pts)]
    o += ['\t%g %g %g' % p for p in pts]
    o.append('NORMALS %d' % len(polys))
    o += ['\t' + ' '.join('%g %g %g' % tuple(round(float(c), 4) for c in n) for n in ns) for _, ns, _ in polys]
    o.append('POLYGONS %d' % len(polys))
    o += ['\t200 3 %d %d %d ' % tuple(ids) + ' '.join('%.6f %.6f' % uv for uv in uvs) for ids, _, uvs in polys]
    if part.connectors:
        o.append('CONNECTORS %d' % len(part.connectors))
        # PIE-Anschluesse: ganze Zahlen (x, Tiefe = Modell-z mit vorn negativ, Hoehe) - wie die WZ-Waffen (Muendung 0 -31 9)
        o += ['\t%d %d %d' % (round(c[0]), round(c[2]), round(c[1])) for c in part.connectors]
    open(path, 'w').write('\n'.join(o) + '\n')
    return len(pts), len(polys)


def build_and_write(part, root, page, out_rel, atlas=1024, maxd=None, tc=True, ground=0.0, stride=2):
    ep.PAGE = page
    ep.ATLAS = ep.CELL = atlas
    ep.GRID = 1
    ep.PAD = 6
    buf = ep.Buf()
    ep.pack(part, 0, 0)
    ep.raster(buf, part)
    buf.parts = [part]
    ext = np.array([v[0] for ch in part.charts for t in ch.tris for v in t])
    size = float((ext.max(0) - ext.min(0)).max())
    a = bake_ao(part, buf, maxd if maxd is not None else size * 0.22, stride=stride, ground=ground)
    col, nm, spc, tcm, glw = shade(buf, a, part)
    covered = buf.chart >= 0
    col = ep.dilate(col, covered); nm = ep.dilate(nm, covered); spc = ep.dilate(spc, covered); tcm = ep.dilate(tcm, covered); glw = ep.dilate(glw, covered)
    td = os.path.join(root, 'data', 'base', 'modtex')
    Image.fromarray(col.clip(0, 255).astype(np.uint8)).save(os.path.join(td, page + '.png'))
    Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(os.path.join(td, page + '_nm.png'))
    Image.fromarray(np.repeat(spc.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save(os.path.join(td, page + '_spec.png'))
    has_glow = glw.max() > 1
    gpath = os.path.join(td, page + '_glow.png')
    if has_glow:
        Image.fromarray(glw.clip(0, 255).astype(np.uint8)).save(gpath)
    elif os.path.exists(gpath):
        os.remove(gpath)
    num = page.split('-')[1]
    tpath = os.path.join(td, 'page-%s_tcmask.png' % num)
    if tc:
        Image.fromarray(tcm.clip(0, 255).astype(np.uint8)).save(tpath)
    elif os.path.exists(tpath):
        os.remove(tpath)
    n, t = write_pie(part, os.path.join(root, out_rel), page, tc=tc)
    print('%-22s Punkte %5d Dreiecke %5d Texel/Einheit %.2f Verdeckung %.2f' % (part.name, n, t, part.texel, a[covered].mean()))
    return col, glw


def hexa(p, mat, P8, flags=('brick',)):
    """Sechsflaechner aus 8 Ecken: unten 4 (von oben gesehen gegen den Uhrzeiger: x-z-, x+z-, x+z+, x-z+), oben 4 in derselben Reihenfolge.
    Fuer Schraegen, Daecher, Rampen (ebene Flaechen, Kanten hart)."""
    B = [np.asarray(q, float) for q in P8[:4]]
    T = [np.asarray(q, float) for q in P8[4:]]
    ctr = sum(B + T) / 8.0
    faces = [B[::-1], T, [B[0], B[1], T[1], T[0]], [B[1], B[2], T[2], T[1]], [B[2], B[3], T[3], T[2]], [B[3], B[0], T[0], T[3]]]
    for f in faces:
        n = nrm(np.cross(f[1] - f[0], f[2] - f[0]))
        if np.linalg.norm(n) < 1e-9:
            n = nrm(np.cross(f[2] - f[0], f[3] - f[0]))
        fc = sum(f) / 4.0
        if np.dot(n, fc - ctr) < 0:
            f = f[::-1]; n = -n
        # entartete Flaechen (zwei gleiche Ecken) ueberspringen
        if np.linalg.norm(np.cross(f[1] - f[0], f[2] - f[0])) < 1e-9 and np.linalg.norm(np.cross(f[2] - f[0], f[3] - f[0])) < 1e-9:
            continue
        uniq = []
        for q in f:
            if not any(np.linalg.norm(q - u) < 1e-6 for u in uniq):
                uniq.append(q)
        if len(uniq) < 3:
            continue
        ep.flat_poly(p, mat, uniq, flags=flags, normal=n)


def ladder2(p, mat, b, t, width, side=(1.0, 0.0, 0.0), r=None, rung=None):
    """Leiter von b (Mitte unten) nach t (Mitte oben), Holme seitlich entlang side"""
    S = p.S
    r = S * 0.12 if r is None else r
    rung = S * 0.85 if rung is None else rung
    b = np.asarray(b, float); t = np.asarray(t, float); sd = nrm(side) * width / 2
    for s in (-1, 1):
        bar(p, mat, b + s * sd, t + s * sd, r * 1.3, 6)
    L = np.linalg.norm(t - b)
    n = int(L / rung)
    for k in range(1, n + 1):
        q = b + (t - b) * (k - 0.4) / n
        bar(p, mat, q - sd, q + sd, r, 6)


def speaker(p, c, r):
    """runder Lautsprecher (Rock-Raiders-Geraetehaus-Ecken): dunkelgrauer Ring + Gitter"""
    cyl(p, 'dgrey', c, r, p.S * 0.25, sides=18)
    cyl(p, 'grille', (c[0], c[1] + p.S * 0.25, c[2]), r * 0.8, p.S * 0.06, sides=18)
