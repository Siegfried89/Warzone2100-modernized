#!/usr/bin/env python3
# Bug-Teile fuer Fahrzeuge (Collapse Protocol, Wunsch 12.12. 14:08 "Stossstangen schneeschieber / Panzerdeko, Spikes"):
#   modfrontplow   Schneeschieber: V-Raeumschild aus drei gewoelbten Segmenten mit Scharniersaeulen, Schneidkante, Warnstreifen,
#                  Schubarmen, zwei Hydraulikzylindern mit Schlaeuchen, Seitenschilden und Warnleuchten
#   modfrontdeco   Panzerdeko: geschichtete Bugpanzerung (V-Bug mit scharfer Mittelkante), Schuppenplatten, Scheinwerfer-Gehaeuse,
#                  Leuchtband, Luftgitter, Seitenfinnen
#   modfrontspikes Spikes: Rammbuegel mit geschliffenen Rautendornen, Hauern an den Enden, untere Zahnreihe, Glimmstreifen
# Stil (Nutzer 11.12. 19:02): Supreme Commander - glatte Panzerplatten mit Fugen, Fasen, dunkle Struktur, Leuchtelemente, keine WZ-Teile.
# AAA-Vorgaben (07.12.): echte Geometrie, weiche Normalen, eigene Farb-/Normalen-/Glanz-/Leucht-Karten, eingebackene AO, Spielerfarbe
# ueber die TC-Maske. Alles eigene Inhalte.
# Masse: Anschlussflaeche z = 0 (vorn = -z), Boden y = 0, Breite 64 Einheiten (x -32..32) - die Engine skaliert gleichmaessig auf die
# Fahrzeugbreite (component.cpp modFrontMount).
# Ausgabe (12.12.: GLB statt PIE): data/base/components/weapons/modfront*.glb, data/base/modtex/page-2927-modfront{,_nm,_spec,_glow}.png, page-2927_tcmask.png
import math, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as xg      # Geometrie, Packen, Rastern, AO und PIE-Ausgabe der Anbauteile
from extparts_gen import (Part, M_id, M_t, M_rx, M_ry, M_rz, mul, tp, tn, nrm, add_tri, flat_poly, cbox, lathe, extrude, tube,
                          fbm, rivets)

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
PAGE = 'page-2927-modfront'
xg.PAGE = PAGE
xg.ATLAS = 2048
xg.GRID = 2                  # 2x2 Zellen (3 Teile) - hohe Texeldichte
xg.CELL = xg.ATLAS // xg.GRID


# ---------------------------------------------------------------------------------------------------------------------------------
# zusaetzliche Geometrie
# ---------------------------------------------------------------------------------------------------------------------------------
def sweep(part, prof, x0, x1, M, matf, sharp=35.0, cap_mat=None, flags=()):
    """Geschlossenes Profil prof = [(a, y)] (a = lokales z, vorn negativ) entlang lokal x von x0 bis x1. Weiche Normalen ueber Knicke
    unter `sharp` Grad desselben Materials, sonst scharfe Kante (neue Insel). matf(i) = Material der Kante i -> i+1.
    Inselkoordinaten: u = Lage entlang x, v = Bogenlaenge im Profil."""
    P = [np.array(p, dtype=float) for p in prof]
    area = sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P)))
    idx = list(range(len(P)))
    if area < 0:
        P.reverse()
        idx.reverse()
    n = len(P)
    mats = [matf(idx[i]) if area >= 0 else matf(idx[(i + 1) % n]) for i in range(n)]
    en = []
    for i in range(n):
        d = P[(i + 1) % n] - P[i]
        en.append(nrm((d[1], -d[0])))      # (n_a, n_y) nach aussen (Umlauf gegen den Uhrzeigersinn)
    def smooth(i):    # Knick am Punkt i (zwischen Kante i-1 und i) weich?
        a, b = en[i - 1], en[i]
        ang = math.degrees(math.acos(max(-1.0, min(1.0, float(np.dot(a, b))))))
        return ang < sharp and mats[i - 1] == mats[i]
    # Inseln: Laeufe zusammenhaengender weicher Kanten
    start = 0
    for i in range(n):
        if not smooth(i):
            start = i; break
    runs, cur = [], [start]
    for k in range(1, n):
        i = (start + k) % n
        if smooth(i):
            cur.append(i)
        else:
            runs.append(cur); cur = [i]
    runs.append(cur)
    for run in runs:
        ch = part.chart(mats[run[0]], flags)
        v = 0.0
        for j, i in enumerate(run):
            a, b = P[i], P[(i + 1) % n]
            L = float(np.linalg.norm(b - a))
            na = nrm(en[i - 1] + en[i]) if (j > 0) else en[i]
            nb = nrm(en[i] + en[(i + 1) % n]) if (j < len(run) - 1) else en[i]
            Na = (0.0, na[1], na[0]); Nb = (0.0, nb[1], nb[0])
            q = [(x0, a[1], a[0]), (x1, a[1], a[0]), (x1, b[1], b[0]), (x0, b[1], b[0])]
            uv = [(x0, v), (x1, v), (x1, v + L), (x0, v + L)]
            add_tri(ch, M, [q[0], q[1], q[2]], [Na, Na, Nb], [uv[0], uv[1], uv[2]])
            add_tri(ch, M, [q[0], q[2], q[3]], [Na, Nb, Nb], [uv[0], uv[2], uv[3]])
            v += L
    if cap_mat:
        for x, s in ((x0, -1), (x1, 1)):
            pts = [(x, p[1], p[0]) for p in P]
            flat_poly(part, cap_mat, pts if s > 0 else list(reversed(pts)), M, flags, normal=(s, 0, 0))


def M_frame(p0, p1, up=(0.0, 1.0, 0.0)):
    """Lage eines Balkens von p0 nach p1: lokal z = Laengsachse, Mitte = Ursprung"""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    z = nrm(p1 - p0)
    upv = np.asarray(up, float)
    if abs(np.dot(z, upv)) > 0.95:
        upv = np.array([1.0, 0.0, 0.0])
    x = nrm(np.cross(upv, z)); y = np.cross(z, x)
    M = np.eye(4); M[:3, 0] = x; M[:3, 1] = y; M[:3, 2] = z; M[:3, 3] = (p0 + p1) * 0.5
    return M, float(np.linalg.norm(p1 - p0))


def beam(part, mat, p0, p1, w, h, c=0.3, edge_mat=None):
    M, L = M_frame(p0, p1)
    cbox(part, mat, (w, h, L), c, M, edge_mat=edge_mat)


def plate_ay(part, mat, poly_ay, thick, M, side_mat=None):
    """Platte mit Umriss in (a, y) (a = z), Dicke entlang x (mittig)"""
    extrude(part, mat, poly_ay, thick, mul(M, M_ry(-math.pi / 2)), side_mat=side_mat)


def hydraulic(part, p0, p1, r_cyl=1.15, r_rod=0.55, frac=0.58):
    """Hydraulikzylinder: dunkler Zylinder ab p0, verchromte Kolbenstange bis p1, Augen an beiden Enden"""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    m = p0 + (p1 - p0) * frac
    tube(part, 'sc_dark', [p0, p0 + (m - p0) * 0.08, m - (m - p0) * 0.05, m], r_cyl, 12, radii=[r_cyl * 0.85, r_cyl, r_cyl, r_cyl * 0.9])
    tube(part, 'chrome', [m - (m - p0) * 0.02, p1], r_rod, 10)
    for p in (p0, p1):     # Augen (Gelenk) quer
        M = mul(M_t(*p), M_rz(math.pi / 2))
        lathe(part, 'sc_dark', [(-0.9, 0.0), (-0.9, 1.05), (0.9, 1.05), (0.9, 0.0)], 10, M, sharp=60)
        lathe(part, 'steel', [(-1.25, 0.0), (-1.25, 0.38), (1.25, 0.38), (1.25, 0.0)], 8, M)


# ---------------------------------------------------------------------------------------------------------------------------------
# Die Teile
# ---------------------------------------------------------------------------------------------------------------------------------
def blade_profile():
    """Raeumschild-Querschnitt (a, y): gewoelbte Front (Kreisbogen, Mitte nach hinten), Schneidkante unten, Lippe oben, flacher Ruecken"""
    pts = [(-13.7, 0.25)]                       # Schneidkante unten vorn
    c = (-20.0, 8.0); R = 10.0
    for k in range(13):
        t = math.radians(-40 + 85 * k / 12)
        pts.append((c[0] + R * math.cos(t), c[1] + R * math.sin(t)))
    pts += [(-14.1, 15.9), (-14.7, 16.55), (-14.3, 17.15), (-9.6, 17.0), (-8.6, 16.2), (-8.6, 1.4), (-9.4, 0.25)]
    return pts


def blade_mat(i):
    # Kanten: 0 = Schneidkante, 1..2 = Warnstreifen, 3..12 = Schild (Spielerfarbe), 13.. = Lippe/Ruecken (dunkel), letzte = Unterseite
    if i == 0:
        return 'sc_blade'
    if i in (1, 2):
        return 'sc_hazard'
    if i <= 12:
        return 'sc_panel'
    if i == 20:
        return 'sc_blade'
    return 'sc_dark'


def part_plow():
    p = Part('modfrontplow')
    prof = blade_profile()
    CX = 9.2                    # halbe Breite des Mittelsegments
    WING = 23.6                 # Laenge der Fluegel
    YAW = math.radians(14)      # Fluegel nach hinten gepfeilt (V-Schild)
    sweep(p, prof, -CX, CX, M_id(), blade_mat)
    Ms = {}
    for sgn in (1, -1):
        M = mul(M_t(sgn * CX, 0, 0), M_ry(-sgn * YAW))
        Ms[sgn] = M
        x0, x1 = (0.0, WING) if sgn > 0 else (-WING, 0.0)
        sweep(p, prof, x0, x1, M, blade_mat)
        # Seitenschild am Fluegelende: groesseres Profil, Kanten dunkel
        side = [(-15.6, 0.25), (-11.5, 0.25), (-7.4, 1.6), (-7.4, 17.4), (-10.0, 18.6), (-15.4, 18.0), (-16.2, 16.6), (-14.6, 9.0)]
        plate_ay(p, 'sc_panel', side, 0.9, mul(M, M_t(sgn * (WING + 0.45), 0, 0)), side_mat='sc_dark')
        # Warnleuchte oben auf dem Seitenschild
        Mt = mul(M, M_t(sgn * (WING + 0.45), 18.4, -11.6))
        cbox(p, 'sc_dark', (1.8, 1.2, 2.6), 0.25, Mt)
        lathe(p, 'sc_amber', [(0.55, 1.05), (1.4, 1.05), (1.9, 0.8), (2.15, 0.0)], 12, mul(Mt, M_t(0, 0.0, 0)), sharp=70)
        # Rueckenrippen
        for xr in (6.5, 13.5, 20.0):
            rib = [(-8.7, 1.5), (-8.7, 15.8), (-6.7, 14.2), (-5.4, 9.0), (-6.4, 3.0)]
            plate_ay(p, 'sc_dark', rib, 0.8, mul(M, M_t(sgn * xr, 0, 0)))
        # Querholm hinten
        a0 = tp(M, (sgn * 2.0, 8.6, -7.9)); a1 = tp(M, (sgn * (WING - 1.5), 8.6, -7.9))
        beam(p, 'sc_dark', a0, a1, 1.6, 2.2, 0.35)
    # Scharniersaeulen zwischen Mittelteil und Fluegeln
    for sgn in (1, -1):
        Mh = M_t(sgn * CX, 0, -11.2)
        lathe(p, 'sc_dark', [(0.4, 0.0), (0.4, 1.7), (17.6, 1.7), (17.6, 0.0)], 12, Mh, sharp=60)
        for y in (3.0, 9.0, 15.0):
            lathe(p, 'steel', [(y - 0.7, 0.0), (y - 0.7, 2.05), (y + 0.7, 2.05), (y + 0.7, 0.0)], 12, Mh, sharp=60)
        lathe(p, 'chrome', [(17.6, 0.0), (17.6, 0.9), (18.4, 0.7), (18.6, 0.0)], 10, Mh)
    # Rippen und Querholm im Mittelteil
    for xr in (-4.5, 0.0, 4.5):
        rib = [(-8.7, 1.5), (-8.7, 15.8), (-6.7, 14.2), (-5.4, 9.0), (-6.4, 3.0)]
        plate_ay(p, 'sc_dark', rib, 0.8, M_t(xr, 0, 0))
    beam(p, 'sc_dark', (-CX, 8.6, -7.9), (CX, 8.6, -7.9), 1.6, 2.2, 0.35)
    # Haltebruecke am Fahrzeug (steckt teils im Rumpf)
    cbox(p, 'sc_dark', (34.0, 11.0, 2.2), 0.5, M_t(0, 9.5, 1.4), skip=('+z',))
    cbox(p, 'sc_panel', (22.0, 6.0, 0.8), 0.25, M_t(0, 10.5, 0.0))
    # Schubarme: vom Schildruecken zur Haltebruecke
    for sgn in (1, -1):
        beam(p, 'sc_dark', (sgn * 6.0, 4.2, -8.4), (sgn * 13.0, 5.6, 1.0), 2.2, 2.6, 0.45, edge_mat='sc_dark')
        lathe(p, 'steel', [(-1.6, 0.0), (-1.6, 1.0), (1.6, 1.0), (1.6, 0.0)], 10, mul(M_t(sgn * 6.0, 4.2, -7.9), M_rz(math.pi / 2)))
        # Hydraulik oben: von der Bruecke schraeg zum Schildruecken (Lasche am Schild)
        cbox(p, 'sc_dark', (2.6, 2.6, 1.4), 0.3, M_t(sgn * 11.5, 11.8, -8.2))
        hydraulic(p, (sgn * 15.0, 13.2, 0.6), (sgn * 11.5, 11.8, -7.9))
        # Hydraulikschlauch
        tube(p, 'rubber', [(sgn * 16.2, 12.2, 0.4), (sgn * 17.6, 10.2, -1.2), (sgn * 15.6, 11.2, -3.8), (sgn * 13.6, 12.6, -4.6)], 0.32, 7,
             radii=[0.32, 0.32, 0.32, 0.32])
    # Leuchtband oben an der Mittellippe
    cbox(p, 'sc_light', (12.0, 0.5, 0.5), 0.12, M_t(0, 16.95, -14.55))
    return p


def part_deco():
    p = Part('modfrontdeco')
    YAW = math.radians(13)
    HALF = 27.5
    # V-Bug: zwei gepfeilte Haelften mit scharfer Mittelkante
    prof = [(1.0, 3.2), (-2.6, 3.2), (-6.8, 8.2), (-7.3, 13.6), (-5.4, 19.0), (-2.2, 21.2), (1.0, 21.2)]
    def pm(i):
        return {0: 'sc_dark', 1: 'sc_panel', 2: 'sc_panel', 3: 'sc_panel', 4: 'sc_dark', 5: 'sc_dark', 6: 'sc_dark'}.get(i, 'sc_dark')
    for sgn in (1, -1):
        M = M_ry(-sgn * YAW)
        x0, x1 = (0.0, HALF) if sgn > 0 else (-HALF, 0.0)
        sweep(p, prof, x0, x1, M, pm, sharp=30, cap_mat='sc_dark')
        # Leuchtband in der oberen Kehle
        l0, l1 = (2.5, HALF - 2.5) if sgn > 0 else (-HALF + 2.5, -2.5)
        sweep(p, [(-5.95, 17.6), (-6.45, 17.6), (-6.45, 18.3), (-5.95, 18.3)], l0, l1, M, lambda i: 'sc_cyan', sharp=80)
        # Schuppenplatten auf dem unteren Glacis
        for k, xc in enumerate((7.0, 13.5, 20.0)):
            Mk = mul(M, M_t(sgn * xc, 6.1, -5.63), M_rx(math.radians(-40)))
            cbox(p, 'sc_panel', (5.9, 5.0, 0.8), 0.28, Mk, edge_mat='sc_panel')
            cbox(p, 'sc_dark', (1.2, 1.2, 0.5), 0.2, mul(Mk, M_t(0, 1.6, -0.55)))
        # Scheinwerfer-Gehaeuse auf der Steilflaeche
        for xc in (16.5, 21.8):
            Mh = mul(M, M_t(sgn * xc, 12.9, -7.35))
            cbox(p, 'sc_dark', (4.6, 3.4, 1.6), 0.45, Mh)
            cbox(p, 'sc_light', (3.6, 2.4, 0.4), 0.15, mul(Mh, M_t(0, 0, -0.75)))
            cbox(p, 'sc_dark', (4.9, 0.5, 1.6), 0.15, mul(Mh, M_t(0, 1.9, -0.6)))     # Blende
        # Seitenfinne am Ende
        fin = [(1.0, 2.0), (-4.2, 2.0), (-9.6, 7.0), (-10.2, 12.0), (-7.8, 22.6), (-3.0, 23.4), (1.0, 22.0)]
        plate_ay(p, 'sc_panel', fin, 1.1, mul(M, M_t(sgn * (HALF + 0.5), 0, 0)), side_mat='sc_dark')
        cbox(p, 'sc_hazard', (1.25, 10.0, 0.6), 0.12, mul(M, M_t(sgn * (HALF + 0.5), 17.25, -9.3), M_rx(math.radians(12.8))))
        # Bolzenreihe auf der Kehlkante
        for xb in np.linspace(4.0, HALF - 3.0, 6):
            lathe(p, 'steel', [(0.0, 0.42), (0.28, 0.42), (0.4, 0.25), (0.42, 0.0)], 6, mul(M, M_t(sgn * xb, 20.05, -3.9), M_rx(math.radians(-34.5))))
    # Luftgitter in der Mitte des unteren Glacis: Rahmen + waagerechte Lamellen
    g0 = np.array([-2.6, 3.2]); gd = np.array([-4.2, 5.0]); gn = nrm((-5.0, -4.2))     # Glacis (a, y), Richtung, Normale
    c = g0 + gd * 0.5 + gn * 0.25
    cbox(p, 'sc_dark', (11.5, 5.4, 0.5), 0.2, mul(M_t(0, c[1], c[0]), M_rx(math.radians(-40))))
    for k in range(5):
        q = g0 + gd * (0.2 + 0.15 * k) + gn * 0.75
        cbox(p, 'sc_vent', (10.2, 0.28, 1.1), 0.06, mul(M_t(0, q[1], q[0]), M_rx(math.radians(-20))))
    # Mittelkamm (Ramm-Nase) mit Abzeichen-Platte
    nose = [(1.0, 9.0), (-8.3, 11.0), (-8.6, 14.2), (-6.0, 20.4), (1.0, 21.6)]
    plate_ay(p, 'sc_dark', nose, 2.0, M_id())
    cbox(p, 'sc_panel', (2.6, 3.6, 0.5), 0.2, mul(M_t(0, 16.3, -7.99), M_rx(math.radians(22.75))))
    return p


def spike(part, M, L, r=1.5, collar=True, tip_mat='spike'):
    """Rautendorn entlang lokal +y (4 Facetten, scharfe Kanten) mit Kragen"""
    if collar:
        lathe(part, 'sc_dark', [(-0.4, r * 1.45), (0.0, r * 1.5), (0.9, r * 1.35), (1.2, r * 1.0)], 8, M, close_ends=False, sharp=60, facet=True)
    prof = [(0.9, r), (L * 0.32, r * 0.78), (L * 0.72, r * 0.36), (L, 0.0)]
    lathe(part, tip_mat, prof, 4, mul(M, M_ry(math.pi / 4)), close_ends=False, sharp=89, facet=True)


def part_spikes():
    p = Part('modfrontspikes')
    # Rammbuegel: Mittelstueck + zwei angewinkelte Enden (gefastes Achteck-Profil)
    prof = [(-2.6, 7.0), (-6.4, 7.0), (-7.6, 8.4), (-7.6, 11.6), (-6.4, 13.0), (-2.6, 13.0), (-1.4, 11.6), (-1.4, 8.4)]
    def bm(i):
        return 'sc_panel' if i in (1, 2, 3) else 'sc_dark'
    CX = 18.5
    sweep(p, prof, -CX, CX, M_id(), bm, sharp=50)
    END = 13.0
    YAW = math.radians(22)
    Mends = {}
    for sgn in (1, -1):
        M = mul(M_t(sgn * CX, 0, 0), M_ry(-sgn * YAW))
        Mends[sgn] = M
        x0, x1 = (0.0, END) if sgn > 0 else (-END, 0.0)
        sweep(p, prof, x0, x1, M, bm, sharp=50, cap_mat='sc_dark')
        # Gelenkmanschette am Knick
        lathe(p, 'sc_dark', [(6.4, 0.0), (6.4, 4.4), (13.6, 4.4), (13.6, 0.0)], 8, M_t(sgn * CX, 0, -4.5), sharp=60, facet=True)
        # Hauer am Ende: nach aussen und vorn
        Mt = mul(M, M_t(sgn * (END - 2.2), 10.0, -7.4), M_ry(-sgn * math.radians(10)), M_rx(-math.pi / 2 + math.radians(4)))
        spike(p, Mt, 13.0, r=1.9)
    # Glimmstreifen in der Buegelfront
    sweep(p, [(-7.75, 9.6), (-7.95, 9.6), (-7.95, 10.4), (-7.75, 10.4)], -CX + 1.0, CX - 1.0, M_id(), lambda i: 'sc_red', sharp=80)
    # Halterungen zum Fahrzeug
    for xs in (-12.0, 0.0, 12.0):
        beam(p, 'sc_dark', (xs, 10.0, -2.0), (xs, 9.0, 2.0), 3.0, 4.4, 0.5)
        cbox(p, 'sc_panel', (5.0, 7.0, 0.7), 0.25, M_t(xs, 10.0, 0.2))
    # Dornen vorn (Mitte am laengsten, leicht nach oben)
    for xs, L in ((0.0, 14.5), (-7.0, 11.0), (7.0, 11.0), (-13.8, 10.0), (13.8, 10.0)):
        M = mul(M_t(xs, 10.0, -7.4), M_rx(-math.pi / 2 + math.radians(5)))
        spike(p, M, L, r=1.7 if xs == 0.0 else 1.45)
    # untere Zahnreihe (kurz, leicht nach unten)
    cbox(p, 'sc_dark', (26.0, 2.2, 3.0), 0.5, M_t(0, 4.6, -3.6))
    for xs in (-9.5, -3.2, 3.2, 9.5):
        M = mul(M_t(xs, 4.6, -4.4), M_rx(-math.pi / 2 - math.radians(14)))
        spike(p, M, 6.0, r=0.95, collar=False)
    for xs in (-11.0, 11.0):      # Stuetzen Zahnleiste -> Buegel
        beam(p, 'sc_dark', (xs, 5.4, -3.6), (xs, 7.6, -4.2), 1.6, 1.4, 0.3)
    return p


PARTS = [part_plow, part_deco, part_spikes]


# ---------------------------------------------------------------------------------------------------------------------------------
# Materialien (Supreme-Commander-Stil): Farbe, Hoehe (-> Normalenkarte), Glanz, Spielerfarben-Maske, Leuchten
# ---------------------------------------------------------------------------------------------------------------------------------
def panel_lines(lu, lv, w, h, seed, su=7.5, sv=5.5, width=0.11):
    """Plattenfugen: Raster mit je Zeile versetzten Stoessen, nur auf groesseren Flaechen -> 0..1 (1 = Fuge)"""
    if w < 3.0 or h < 2.0:
        return np.zeros_like(lu)
    rows = np.floor(lv / sv)
    off = xg.hash2(rows.astype(np.int64), 3, seed) * su
    fu = np.abs(((lu + off) / su + 0.5) % 1.0 - 0.5) * su
    fv = np.abs((lv / sv + 0.5) % 1.0 - 0.5) * sv
    d = np.minimum(fu, fv)
    # nicht direkt am Inselrand (dort ist die echte Kante)
    inner = np.minimum(np.minimum(lu, w - lu), np.minimum(lv, h - lv)) > 0.6
    return np.clip(1 - d / width, 0, 1) * inner


def inset_panels(lu, lv, w, h, seed):
    """vereinzelt eingelassene Rechteckfelder (Wartungsklappen) -> Hoehe -1..0"""
    out = np.zeros_like(lu)
    if w < 6.0 or h < 4.0:
        return out
    rng = np.random.default_rng(seed)
    for _ in range(int(min(4, w * h / 40))):
        cw, chh = rng.uniform(1.6, 3.2), rng.uniform(1.0, 2.2)
        if w - 2.0 - 2 * cw <= 0 or h - 2.0 - 2 * chh <= 0:
            continue
        cx, cy = rng.uniform(1.0 + cw, w - 1.0 - cw), rng.uniform(1.0 + chh, h - 1.0 - chh)
        dx = np.abs(lu - cx) - cw; dy = np.abs(lv - cy) - chh
        dd = np.maximum(dx, dy)
        out = np.minimum(out, np.where(dd < 0, -np.clip(-dd / 0.12, 0, 1), 0.0))
    return out


def shade(buf, ao_full):
    S = xg.ATLAS
    col = np.zeros((S, S, 3)); hgt = np.zeros((S, S)); spc = np.zeros((S, S)); tcm = np.zeros((S, S)); glw = np.zeros((S, S, 3))
    for gid, (part, ch) in enumerate(buf.charts):
        m = buf.chart == gid
        if not m.any():
            continue
        cu, cv = buf.cu[m], buf.cv[m]
        pos = buf.pos[m]
        uvs = np.array([v[2] for t in ch.tris for v in t]); mn = uvs.min(0); mx = uvs.max(0)
        w, h = (mx - mn)
        lu, lv = cu - mn[0], cv - mn[1]
        seed = (gid * 7919 + 31) % 100000
        n1 = fbm(cu * 0.9, cv * 0.9, seed, 4) - 0.5
        n2 = fbm(cu * 6.0, cv * 6.0, seed + 3, 3) - 0.5
        edge = 'edge' in ch.flags
        mat = ch.mat
        N = len(cu)
        C = np.zeros((N, 3)); Hh = np.zeros(N); Sp = np.zeros(N); Tc = np.zeros(N); G = np.zeros((N, 3))
        grime = np.clip(1.0 - pos[:, 1] / 5.0, 0, 1) * 0.22           # Schmutz/Schneematsch unten
        if mat == 'sc_panel':
            pl = panel_lines(lu, lv, w, h, seed)
            ip = inset_panels(lu, lv, w, h, seed + 5)
            ring = np.clip(1 - np.abs(ip + 0.5) / 0.5, 0, 1) * (ip < -0.05)   # Rand der Klappen
            scr = np.clip((fbm(cu * 0.3, cv * 7.0, seed + 21, 3) - 0.76) * 9, 0, 1) * 0.5
            wear = np.clip(0.35 + 1.8 * n1 + 0.6 * n2, 0, 1) if edge else scr
            base = 196 + 12 * n1 + 5 * n2          # hell: die Spielerfarbe (Tarnmuster) wird darueber multipliziert
            paint = np.stack([base, base, base], -1)
            metal = np.stack([150 + 14 * n2, 153 + 14 * n2, 160 + 14 * n2], -1)
            C = paint * (1 - wear[:, None]) + metal * wear[:, None]
            C = C * (1 - 0.55 * pl[:, None]) - 8 * ring[:, None]
            C = C * (1 - grime[:, None]) + 38 * grime[:, None]
            Hh = -0.06 * pl + 0.035 * ip - 0.02 * wear + 0.004 * n2
            Sp = 105 + 14 * n2 + wear * 120 - 40 * pl
            Tc = np.clip(240 * (1 - wear) * (1 - 0.8 * pl) - 30 * ring, 0, 255)
        elif mat in ('sc_dark', 'sc_vent'):
            brush = fbm(cu * 0.5, cv * 14.0, seed + 2, 3) - 0.5
            b = np.array([74.0, 78.0, 86.0]) if mat == 'sc_dark' else np.array([40.0, 42.0, 47.0])
            C = b[None] + (10 * brush + 7 * n1)[:, None]
            pl = panel_lines(lu, lv, w, h, seed, su=9.0, sv=6.5, width=0.09)
            bolts = rivets(lu, lv, w, h, inset=0.7, step=3.6, r=0.3)
            if edge:
                C = C * 0.72 + 0.28 * np.array([128.0, 132, 140])
            C = C * (1 - 0.45 * pl[:, None]) + bolts[:, None] * 28
            C = C * (1 - grime[:, None] * 0.6) + 30 * grime[:, None] * 0.6
            Hh = 0.11 * bolts - 0.05 * pl + 0.003 * brush
            Sp = 140 + 40 * brush + bolts * 90 + (60 if edge else 0) - 50 * pl
            if mat == 'sc_vent':
                Sp = Sp * 0.6
        elif mat == 'sc_hazard':
            t = (lu + lv) / 1.6
            band = (np.floor(t) % 2) == 0
            soft = np.clip(np.abs((t % 1.0) - 0.5) * 2 * 6 - 0.5, 0, 1)   # weiche Streifenkante
            yel = np.array([214.0, 168.0, 36.0]); blk = np.array([30.0, 30.0, 33.0])
            C = np.where(band[:, None], yel[None], blk[None]) * (1 + 0.08 * n1[:, None])
            chips = np.clip((fbm(cu * 1.1, cv * 1.1, seed + 9, 5) - 0.68) * 6, 0, 1)
            C = C * (1 - chips[:, None]) + np.array([140.0, 142, 148])[None] * chips[:, None]
            C = C * (1 - grime[:, None]) + 36 * grime[:, None]
            Hh = -0.02 * chips + 0.01 * (1 - soft) * 0
            Sp = 70 + 120 * chips + 10 * n2
        elif mat == 'sc_blade':
            scr = fbm(cu * 0.25, cv * 26.0, seed + 6, 3) - 0.5      # Kratzer quer (Schieberichtung)
            rust = np.clip((fbm(cu * 0.7, cv * 0.7, seed + 8, 4) - 0.62) * 4, 0, 1) * np.clip(lv / max(h, 1e-3), 0, 1)
            C = np.array([156.0, 159.0, 165.0])[None] + (30 * scr + 8 * n1)[:, None]
            C = C * (1 - rust[:, None]) + np.array([104.0, 62, 38])[None] * rust[:, None]
            Hh = 0.004 * scr - 0.01 * rust
            Sp = 215 + 35 * scr - 140 * rust
        elif mat in ('sc_light', 'sc_amber', 'sc_cyan', 'sc_red'):
            colr = {'sc_light': (255.0, 244.0, 220.0), 'sc_amber': (255.0, 168.0, 56.0), 'sc_cyan': (150.0, 230.0, 255.0),
                    'sc_red': (255.0, 76.0, 52.0)}[mat]
            gl = {'sc_light': (255.0, 236.0, 196.0), 'sc_amber': (255.0, 132.0, 24.0), 'sc_cyan': (70.0, 200.0, 255.0),
                  'sc_red': (230.0, 40.0, 20.0)}[mat]
            # Linsen-Riffelung (Fresnel)
            rings = 0.5 + 0.5 * np.sin(np.hypot(lu - w * 0.5, lv - h * 0.5) * 9.0)
            C = np.array(colr)[None] * (0.88 + 0.12 * rings[:, None])
            G = np.array(gl)[None] * (0.85 + 0.15 * rings[:, None])
            if edge:
                G = G * 0.55
            Hh = 0.01 * rings
            Sp = 250 + 0 * cu
        elif mat in ('steel', 'spike'):
            brush = fbm(cu * 0.6, cv * 18.0, seed + 2, 3) - 0.5
            b = np.array([96.0, 99.0, 106.0]) if mat == 'steel' else np.array([70.0, 72.0, 78.0])
            C = b[None] + (24 * brush + 10 * n1)[:, None]
            if mat == 'spike':
                # gehaertete dunkle Basis, blank geschliffene Schneiden und Spitze
                tip = np.clip((lv / max(h, 1e-3) - 0.5) * 2.4, 0, 1)
                heat = np.clip(1 - np.abs(lv / max(h, 1e-3) - 0.42) / 0.12, 0, 1)    # Anlauffarben-Band
                C = C * (1 - tip[:, None]) + np.array([200.0, 203, 210])[None] * tip[:, None]
                C = C * (1 - 0.6 * heat[:, None]) + np.array([118.0, 92, 130])[None] * 0.6 * heat[:, None]
                Sp = 150 + 100 * tip + 25 * brush
            else:
                Sp = 180 + 40 * brush + (50 if edge else 0)
            if edge:
                C = C * 0.7 + 0.3 * np.array([180.0, 183, 190])
            Hh = 0.004 * brush
        elif mat == 'rubber':
            C = np.array([26.0, 26.0, 28.0])[None] + (4 * n2 + 3 * n1)[:, None]
            Hh = 0.01 * n2
            Sp = 40 + 8 * n2
        elif mat == 'chrome':
            scr = np.clip((fbm(cu * 0.4, cv * 22.0, seed + 6, 2) - 0.7) * 6, 0, 1)
            C = np.array([200.0, 205.0, 214.0])[None] + (10 * n1)[:, None] - scr[:, None] * 30
            Hh = -0.004 * scr
            Sp = 255 - 30 * scr
        else:
            C = np.array([255.0, 0, 255])[None] + 0 * cu[:, None]
        col[m] = C; hgt[m] = Hh; spc[m] = Sp; tcm[m] = Tc; glw[m] = G
    texel = np.ones((S, S))
    for pi, part in enumerate(buf.parts):
        cx, cy = pi % xg.GRID, pi // xg.GRID
        texel[cy * xg.CELL:(cy + 1) * xg.CELL, cx * xg.CELL:(cx + 1) * xg.CELL] = part.texel
    covered = buf.chart >= 0
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * texel
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * texel
    same = (np.roll(buf.chart, -1, 1) == np.roll(buf.chart, 1, 1)) & covered
    gx = np.where(same, gx, 0.0)
    same = (np.roll(buf.chart, -1, 0) == np.roll(buf.chart, 1, 0)) & covered
    gy = np.where(same, gy, 0.0)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    cav = np.clip(0.5 + 6.0 * (hgt - ndimage.uniform_filter(hgt, 5)), 0.0, 1.0)
    shadef = (0.24 + 0.76 * ao_full) * (0.86 + 0.14 * cav)
    lit = glw.max(-1) > 1
    col = np.where(lit[..., None], col, col * shadef[..., None])
    spc = spc * (0.35 + 0.65 * ao_full)
    return col, nm, spc, tcm, glw


def write_glb(part, path, page, flags=0x10200, polyflags=0x200):
    """Collapse-Protocol-GLB (siehe lib/ivis_opengl/imdload.cpp iV_ProcessGLB): Spiel-Modellkoordinaten, eine Ebene = ein Wurzelknoten,
    Texturen als Dateinamen der Seiten, Flags/Anschluesse in "extras"."""
    import json, struct
    verts, vidx, idx = [], {}, []
    for ch in part.charts:
        for t in ch.ptris:
            tri = []
            for (p, n, uvl, px) in t:
                key = (tuple(round(float(c), 4) for c in p), tuple(round(float(c), 4) for c in n),
                       (round(px[0] / xg.ATLAS, 6), round(px[1] / xg.ATLAS, 6)))
                if key not in vidx:
                    vidx[key] = len(verts); verts.append(key)
                tri.append(vidx[key])
            if len(set(tri)) == 3 and len({verts[i][0] for i in tri}) == 3:
                idx += tri
    pos = np.array([v[0] for v in verts], np.float32)
    nor = np.array([v[1] for v in verts], np.float32)
    uv = np.array([v[2] for v in verts], np.float32)
    ind = np.array(idx, np.uint16 if len(verts) < 65535 else np.uint32)
    blobs, views, accs = [], [], []
    off = 0
    def add(arr, target, comp, typ, minmax=False):
        nonlocal off
        b = arr.tobytes()
        pad = (-len(b)) % 4
        views.append({'buffer': 0, 'byteOffset': off, 'byteLength': len(b), 'target': target})
        a = {'bufferView': len(views) - 1, 'componentType': comp, 'count': int(arr.shape[0]), 'type': typ}
        if minmax:
            a['min'] = [float(x) for x in arr.min(0)]; a['max'] = [float(x) for x in arr.max(0)]
        accs.append(a)
        blobs.append(b + b'\0' * pad); off += len(b) + pad
        return len(accs) - 1
    aP = add(pos, 34962, 5126, 'VEC3', True)
    aN = add(nor, 34962, 5126, 'VEC3')
    aT = add(uv, 34962, 5126, 'VEC2')
    aI = add(ind, 34963, 5123 if ind.dtype == np.uint16 else 5125, 'SCALAR')
    binb = b''.join(blobs)
    doc = {
        'asset': {'version': '2.0', 'generator': 'Collapse Protocol tools/collapse/frontparts_gen.py'},
        'scene': 0, 'scenes': [{'nodes': [0], 'extras': {'wz_type': flags}}],
        'nodes': [{'name': part.name, 'mesh': 0, 'extras': {'wz_type': flags, 'wz_polyflags': polyflags}}],
        'meshes': [{'name': part.name, 'primitives': [{'attributes': {'POSITION': aP, 'NORMAL': aN, 'TEXCOORD_0': aT}, 'indices': aI,
                                                       'material': 0}]}],
        'materials': [{'name': page, 'pbrMetallicRoughness': {'baseColorTexture': {'index': 0}, 'metallicFactor': 0.0},
                       'normalTexture': {'index': 1}, 'extras': {'wz_specularmap': page + '_spec.png'}}],
        'textures': [{'source': 0}, {'source': 1}],
        'images': [{'uri': page + '.png'}, {'uri': page + '_nm.png'}],
        'buffers': [{'byteLength': len(binb)}],
        'bufferViews': views, 'accessors': accs,
    }
    js = json.dumps(doc, separators=(',', ':')).encode()
    js += b' ' * ((-len(js)) % 4)
    total = 12 + 8 + len(js) + 8 + len(binb)
    with open(path, 'wb') as f:
        f.write(struct.pack('<4sII', b'glTF', 2, total))
        f.write(struct.pack('<I4s', len(js), b'JSON')); f.write(js)
        f.write(struct.pack('<I4s', len(binb), b'BIN\0')); f.write(binb)
    return len(verts), len(idx) // 3


def main():
    buf = xg.Buf()
    buf.parts = []
    for i, fn in enumerate(PARTS):
        part = fn()
        cx, cy = i % xg.GRID, i // xg.GRID
        xg.pack(part, cx, cy)
        xg.raster(buf, part)
        buf.parts.append(part)
        print(part.name, 'Dreiecke', sum(len(c.tris) for c in part.charts), flush=True)
    # AO ist teuer: Ergebnis je Geometrie (Hash ueber alle Dreiecke und Atlas-Lagen) zwischenspeichern
    import hashlib, tempfile
    hsh = hashlib.sha1()
    for part in buf.parts:
        for ch in part.charts:
            hsh.update(repr([(tuple(np.round(v[0], 4)), tuple(np.round(v[3], 2))) for t in ch.ptris for v in t]).encode())
    cache = os.path.join(tempfile.gettempdir(), 'frontparts_ao_%s.npy' % hsh.hexdigest()[:16])
    if os.path.exists(cache):
        ao = np.load(cache)
        print('AO aus dem Zwischenspeicher', flush=True)
    else:
        ao = np.ones((xg.ATLAS, xg.ATLAS))
        for i, part in enumerate(buf.parts):
            cx, cy = i % xg.GRID, i // xg.GRID
            a = xg.bake_ao(part, buf, cx, cy, stride=4)
            ao[cy * xg.CELL:(cy + 1) * xg.CELL, cx * xg.CELL:(cx + 1) * xg.CELL] = a
            print('AO', part.name, flush=True)
        np.save(cache, ao)
    col, nm, spc, tcm, glw = shade(buf, ao)
    covered = buf.chart >= 0
    col = xg.dilate(col, covered); nm = xg.dilate(nm, covered); spc = xg.dilate(spc, covered)
    tcm = xg.dilate(tcm, covered); glw = xg.dilate(glw, covered)
    td = os.path.join(ROOT, 'data', 'base', 'modtex')
    Image.fromarray(col.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '.png'))
    Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_nm.png'))
    Image.fromarray(np.repeat(spc.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save(os.path.join(td, PAGE + '_spec.png'))
    Image.fromarray(tcm.clip(0, 255).astype(np.uint8)).save(os.path.join(td, 'page-2927_tcmask.png'))
    Image.fromarray(glw.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_glow.png'))
    for part in buf.parts:
        n, t = write_glb(part, os.path.join(ROOT, 'data', 'base', 'components', 'weapons', part.name + '.glb'), PAGE)
        print(part.name, 'Punkte', n, 'Dreiecke', t, 'Texel/Einheit %.1f' % part.texel)
    print('ok')


if __name__ == '__main__':
    main()
