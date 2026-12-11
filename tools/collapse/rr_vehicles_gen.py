#!/usr/bin/env python3
# Rock-Raiders-Flotte (Collapse Protocol, Wunsch 07.12. 17:47, Bilder w/ref/0712_1747/02, 06, 07, 09, 12, 14, 15): Teile fuer die Hull Forge
# (eigener Reiter "Rock Raiders") und fertige Verbundrumpfe (data/base/composites/rr_*.json):
#   Granite Grinder (Bohr-Torso auf zwei Ketten, Bild 07), Chrome Crusher (Bild 12), Lader mit Schaufel und Kaefig (Bild 06 links),
#   Doppelbohrer mit Schlaeuchen (Bild 06 Mitte), Zugmaschine mit Chrom-Raeumschild + Anhaenger mit Dreieck-Containern (Bild 14),
#   kleiner Kipplaster (Bild 15), Hovercraft (Bild 02/10); Laufwerke im Stil (Ketten grau/tuerkis mit Warnstreifen, grosse Reifen),
#   gerillter Chrom-Bohrer (dreht sich beim Fahren), Mining-Laser (Bild 09) als Waffe, seltenes Bauteil Schuessel mit gruenem Laser.
# Eigene Nachbauten ohne Noppen und ohne Marke. Masse wie die WZ-Rumpfe (mittel etwa 34 breit, 75 lang).
# Ausgabe: data/base/components/{bodies,prop,weapons}/modrr_*.pie, data/base/modtex/page-295x-modrr*.png
import math, os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as ep   # noqa: E402
import rr_kit as k          # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]
S = 3.0   # Noppenmass der Fahrzeuge


def stadium(z0, z1, y0, y1, n=8):
    """Kettenumriss (z, y): Gerade oben/unten, halbrunde Enden"""
    r = (y1 - y0) / 2.0
    yc = (y0 + y1) / 2.0
    pts = []
    for i in range(n + 1):
        a = -math.pi / 2 + math.pi * i / n
        pts.append((z1 - r + math.cos(a) * r, yc + math.sin(a) * r))
    for i in range(n + 1):
        a = math.pi / 2 + math.pi * i / n
        pts.append((z0 + r + math.cos(a) * r, yc + math.sin(a) * r))
    return pts


def cage(p, pts_bottom, pts_top, r=0.9, mat='brown'):
    """Ueberrollkaefig: Pfosten von unten nach oben, oberer Ring, Kreuzstreben oben"""
    n = len(pts_bottom)
    for i in range(n):
        k.bar(p, mat, pts_bottom[i], pts_top[i], r, 6)
    k.poly_tube(p, mat, list(pts_top) + [pts_top[0]], r, 6)
    k.bar(p, mat, pts_top[0], pts_top[n // 2], r * 0.9, 6)
    if n >= 4:
        k.bar(p, mat, pts_top[1], pts_top[(n // 2 + 1) % n], r * 0.9, 6)


def seat(p, c, w=6.0):
    x, y, z = c
    k.box(p, 'black', (x - w / 2, y, z - w / 2), (x + w / 2, y + 2, z + w / 2), bevel=0.4, flags=())
    k.box(p, 'black', (x - w / 2, y, z + w / 2 - 1.5), (x + w / 2, y + 7, z + w / 2), bevel=0.4, flags=())


# ---------------------------------------------------------------------------------------------------------------------------------
# Laufwerke
# ---------------------------------------------------------------------------------------------------------------------------------
def tracks():
    p = k.RRPart('modrr_tracks', S)
    for sx in (-1, 1):
        xi, xo = sx * 20.0, sx * 40.0
        x0, x1 = min(xi, xo), max(xi, xo)
        k.prism(p, 'track', stadium(-40, 40, 0.5, 21.5), x0, x1, flags=())
        # Laufrollen aussen
        for z in (-26, -9, 9, 26):
            k.cyl(p, 'lgrey', (xo + sx * 0.2, 11, z), 6.5, 1.6, axis='x' if sx > 0 else '-x', sides=14)
            k.cyl(p, 'dgrey', (xo + sx * 1.6, 11, z), 2.6, 1.0, axis='x' if sx > 0 else '-x', sides=10)
        # Gehaeuse oben: grau, tuerkise Seitenblende, Warnstreifen vorn
        k.box(p, 'lgrey', (x0 - 0.5, 21, -34), (x1 + 0.5, 27, 34))
        k.box(p, 'teal', (xo - sx * 0.5 - 0.6, 14, -30), (xo + sx * 1.2, 26, 30), flags=())
        k.box(p, 'hazard', (x0, 21.5, -37), (x1, 26.5, -34), bevel=0.3, flags=())
        k.box(p, 'dgrey', (x0, 21.5, 34), (x1, 26.5, 37))
        k.light(p, (xo - sx * 3, 27, -30), 1.2, 'lamp_orange', h=1.8)
    return p


def wheels():
    p = k.RRPart('modrr_wheels', S)
    for sx in (-1, 1):
        for z in (-26, 26):
            x = sx * 31.0
            # grosser Reifen mit Profil (Querbloecke): Lathe um die x-Achse
            prof = [(-7.0, 0.0), (-7.0, 9.0), (-6.2, 12.6), (-4.0, 14.0), (4.0, 14.0), (6.2, 12.6), (7.0, 9.0), (7.0, 0.0)]
            k.lathe(p, 'rubber', prof, (x, 14, z), axis='x', sides=20, sharp=60.0)
            k.cyl(p, 'lgrey', (x + sx * 6.9, 14, z), 7.5, 1.2, axis='x' if sx > 0 else '-x', sides=16)
            k.cyl(p, 'dgrey', (x + sx * 7.9, 14, z), 3.0, 1.4, axis='x' if sx > 0 else '-x', sides=10)
            k.bar(p, 'dgrey', (sx * 16, 14, z), (x, 14, z), 2.2, 8)
    for z in (-26, 26):
        k.box(p, 'dgrey', (-17, 11, z - 4), (17, 17, z + 4))
    k.box(p, 'dgrey', (-6, 12, -26), (6, 16, 26))
    return p


def hoverskirt():
    p = k.RRPart('modrr_hoverskirt', S)
    k.prism(p, 'black', [(-40, 0), (40, 0), (44, 10), (-46, 10)], -24, 24, flags=())
    k.box(p, 'dgrey', (-22, 10, -42), (22, 14, 40))
    k.box(p, 'hazard', (-22, 10.5, -44.5), (22, 13.5, -42), bevel=0.3, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Bohrer (dreht sich), seltene Schuessel
# ---------------------------------------------------------------------------------------------------------------------------------
def drill_part():
    p = k.RRPart('modrr_drill', S)
    k.cyl(p, 'dgrey', (0, 0, 0), 6.0, 4.0, axis='-z', sides=14)
    k.cyl(p, 'lgrey', (0, 0, -4), 7.2, 2.0, axis='-z', sides=16)
    k.drill(p, (0, 0, -6), 30.0, 8.0, axis='-z', turns=8, sides=20)
    return p


def raredish_part():
    p = k.RRPart('modrr_raredish', S)
    s = 0.32
    k.box(p, 'dgrey', (-3, 0, -3), (3, 4, 3))
    M = ep.mul(ep.M_t(0, 6, 0), ep.M_rx(-0.5))
    k.cyl(p, 'dgrey', (0, -2, 0), 5 * s, 4, M=M, sides=10)
    prof = [(10 * s + 22 * s * (q / 6.0) ** 2, 46 * s * q / 6.0) for q in range(6, 2, -1)]
    k.lathe(p, 'lgrey', prof, (0, 0, 0), M=M, sides=20)
    t = 0.8 * s
    prof_u = [(10 * s + 22 * s * (q / 6.0) ** 2 - t, 46 * s * q / 6.0) for q in range(0, 7)]
    k.lathe(p, 'dgrey', prof_u, (0, 0, 0), M=M, sides=20)
    k.lathe(p, 'lgrey', [(10 * s + 22 * s - t, 46 * s), (10 * s + 22 * s, 46 * s)], (0, 0, 0), M=M, sides=20)
    k.lathe(p, 'glass', [(10 * s + 22 * s * (2.6 / 6.0) ** 2 + 0.3 * s, 46 * s * 2.6 / 6.0), (10.6 * s, 0.0)], (0, 0, 0), M=M, sides=20)
    k.cyl(p, 'dgrey', (0, 10 * s, 0), 3 * s, 26 * s, M=M, sides=8)
    k.cyl(p, 'lamp_red', (0, 36 * s, 0), 2.4 * s, 3 * s, M=M, sides=8)
    for a in range(3):
        ang = a * 2 * math.pi / 3
        A = ep.tp(M, (math.cos(ang) * 40 * s, 10 * s + 22 * s * (40 / 46.0) ** 2, math.sin(ang) * 40 * s))
        B = ep.tp(M, (0, 30 * s, 0))
        k.bar(p, 'dgrey', A, B, 0.9 * s, 6)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Granite Grinder (Bild 07): Drehkranz tuerkis/gelb, eckige graue Wanne mit Warnschild, brauner Kaefig ueber dem Sitz, Schulterbloecke,
# links Arm mit Bohrer-Aufnahme (Bohrer = eigenes Teil), rechts Greifarm mit Steuerkasten
# ---------------------------------------------------------------------------------------------------------------------------------
def grinder():
    p = k.RRPart('modrr_grinder', S)
    k.box(p, 'dgrey', (-18, 18, -24), (18, 26, 26))
    k.cyl(p, 'yellow', (0, 26, 0), 17.0, 2.0, sides=20)
    k.cyl(p, 'teal', (0, 28, 0), 15.0, 3.0, sides=20)
    # Wanne: vorn schraeg
    k.hexa(p, 'dgrey', [(-12, 31, -10), (12, 31, -10), (12, 31, 14), (-12, 31, 14), (-15, 46, -20), (15, 46, -20), (15, 46, 14), (-15, 46, 14)])
    k.hexa(p, 'hazard', [(-8, 34, -13.4), (8, 34, -13.4), (8, 34, -12.6), (-8, 34, -12.6), (-9.6, 42, -18.2), (9.6, 42, -18.2), (9.6, 42, -17.4), (-9.6, 42, -17.4)], flags=())
    for sx in (-1, 1):
        k.box(p, 'lgrey', (sx * 15, 33, -14), (sx * 17, 46, 12), flags=())
        k.box(p, 'grille', (sx * 17, 36, -8), (sx * 17.6, 43, 6), bevel=0.2, flags=())
        k.box(p, 'teal', (sx * 15.5, 33, 2), (sx * 17.3, 37, 12), bevel=0.3, flags=())
    seat(p, (0, 46, 2), 7)
    k.hexa(p, 'panel', [(-6, 46, -14), (6, 46, -14), (6, 46, -10), (-6, 46, -10), (-6, 51, -12.5), (6, 51, -12.5), (6, 52, -10), (-6, 52, -10)], flags=())
    # Kaefig
    cage(p, [(-13, 46, -18), (13, 46, -18), (13, 46, 12), (-13, 46, 12)], [(-8, 62, -12), (8, 62, -12), (8, 62, 8), (-8, 62, 8)], r=1.0)
    k.bar(p, 'brown', (-13, 54, -15), (13, 54, -15), 0.9, 6)
    # Schulterbloecke + Gelenke
    for sx in (-1, 1):
        k.box(p, 'dgrey', (sx * 16, 44, -4), (sx * 28, 62, 14))
        k.box(p, 'black', (sx * 17, 56, -2), (sx * 27, 64, 10))
        k.box(p, 'yellow', (sx * 18, 62, 8), (sx * 24, 64, 12), flags=())
        k.cyl(p, 'lgrey', (sx * 28, 52, 4), 5.0, 5.0, axis='x' if sx > 0 else '-x', sides=14)
        k.light(p, (sx * 22, 64, 0), 1.6, 'glass', h=3)
    # linker Arm (Bohrer)
    k.bar(p, 'black', (-31, 52, 4), (-34, 42, -6), 3.2, 10)
    k.box(p, 'lgrey', (-38, 37, -12), (-30, 47, -2))
    k.cyl(p, 'dgrey', (-34, 42, -12), 4.0, 3.0, axis='-z', sides=12)
    # rechter Arm (Greifer mit Steuerkasten)
    k.bar(p, 'black', (31, 52, 4), (36, 44, -4), 3.0, 10)
    k.box(p, 'lgrey', (33, 40, -10), (40, 48, -2))
    k.bar(p, 'dgrey', (36.5, 40, -6), (36.5, 30, -10), 1.2, 6)
    k.box(p, 'black', (32, 18, -14), (41, 30, -6))
    k.box(p, 'panel', (32.5, 20, -14.6), (40.5, 29, -14), bevel=0.2, flags=())
    k.box(p, 'teamc', (-6, 20, -24.8), (6, 24, -23.8), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Chrome Crusher (Bild 12): langes graues Fahrgestell, tuerkise Flanken, vorn Bohrer-Aufnahme, Kaefig-Kabine, hinten Motor mit Gittern
# ---------------------------------------------------------------------------------------------------------------------------------
def crusher():
    p = k.RRPart('modrr_crusher', S)
    k.box(p, 'dgrey', (-20, 20, -48), (20, 30, 48))
    k.box(p, 'lgrey', (-18, 30, -40), (18, 36, 46))
    for sx in (-1, 1):
        k.box(p, 'teal', (sx * 19.5, 22, -36), (sx * 21.5, 34, 30), flags=())
        k.box(p, 'hazard', (sx * 19.6, 22.5, 30), (sx * 21.6, 29, 40), bevel=0.3, flags=())
    # Nase mit Bohrer-Aufnahme
    k.hexa(p, 'lgrey', [(-14, 20, -48), (14, 20, -48), (14, 20, -40), (-14, 20, -40), (-10, 34, -56), (10, 34, -56), (14, 36, -40), (-14, 36, -40)])
    k.cyl(p, 'dgrey', (0, 28, -54), 7.0, 4.0, axis='-z', sides=14)
    k.hexa(p, 'hazard', [(-10, 34.2, -55), (10, 34.2, -55), (14, 36.2, -41), (-14, 36.2, -41), (-10, 35, -55), (10, 35, -55), (14, 37, -41), (-14, 37, -41)], flags=())
    # Kabine mit Kaefig
    k.box(p, 'dgrey', (-12, 36, -20), (12, 40, 6))
    seat(p, (0, 40, -2), 8)
    k.hexa(p, 'panel', [(-7, 40, -18), (7, 40, -18), (7, 40, -14), (-7, 40, -14), (-7, 45, -16.5), (7, 45, -16.5), (7, 46, -14), (-7, 46, -14)], flags=())
    cage(p, [(-12, 40, -20), (12, 40, -20), (12, 40, 6), (-12, 40, 6)], [(-8, 58, -14), (8, 58, -14), (8, 58, 2), (-8, 58, 2)], r=1.1)
    k.box(p, 'glass', (-9, 44, -21), (9, 52, -20), bevel=0.3, flags=())
    # Motor hinten
    k.box(p, 'teal', (-16, 36, 12), (16, 50, 44))
    k.box(p, 'grille', (-12, 50, 16), (12, 50.6, 40), bevel=0.2, flags=())
    k.box(p, 'grille', (-16.6, 38, 18), (-16, 48, 38), bevel=0.2, flags=())
    k.box(p, 'grille', (16, 38, 18), (16.6, 48, 38), bevel=0.2, flags=())
    for sx in (-1, 1):
        k.cyl(p, 'steel', (sx * 12, 50, 40), 1.6, 10.0, sides=8)
        k.light(p, (sx * 16, 36, -38), 1.6, 'glass', h=2.5)
    k.box(p, 'yellow', (-16, 50, 12), (16, 52, 16), flags=())
    k.box(p, 'teamc', (-8, 42, 44), (8, 48, 44.8), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Lader (Bild 06 links): tuerkis/grau, vorn grosse dunkle Schaufel an gelben Armen, brauner Kaefig, hinten Motor mit Auspuff
# ---------------------------------------------------------------------------------------------------------------------------------
def loader():
    p = k.RRPart('modrr_loader', S)
    k.box(p, 'dgrey', (-16, 18, -30), (16, 28, 34))
    k.box(p, 'teal', (-15, 28, -22), (15, 36, 32))
    k.box(p, 'hazard', (-15.2, 28.5, 32), (15.2, 35, 33), bevel=0.2, flags=())
    seat(p, (0, 36, 0), 8)
    k.hexa(p, 'panel', [(-7, 36, -16), (7, 36, -16), (7, 36, -12), (-7, 36, -12), (-7, 41, -14.5), (7, 41, -14.5), (7, 42, -12), (-7, 42, -12)], flags=())
    cage(p, [(-14, 36, -18), (14, 36, -18), (14, 36, 14), (-14, 36, 14)], [(-9, 56, -12), (9, 56, -12), (9, 56, 8), (-9, 56, 8)], r=1.1)
    # Arme + Schaufel
    for sx in (-1, 1):
        k.bar(p, 'yellow', (sx * 15, 32, -14), (sx * 15, 26, -40), 2.0, 8)
        k.cyl(p, 'lgrey', (sx * 15, 32, -14), 3.0, 3.0, axis='x' if sx > 0 else '-x', sides=10)
    # Schaufel: Boden, Rueckwand, Seitenwangen (dunkel), Schneide (Chrom)
    k.hexa(p, 'dgrey', [(-20, 14, -52), (20, 14, -52), (20, 14, -38), (-20, 14, -38), (-20, 16, -52), (20, 16, -52), (20, 16, -38), (-20, 16, -38)])
    k.hexa(p, 'dgrey', [(-20, 14, -40), (20, 14, -40), (20, 14, -36), (-20, 14, -36), (-20, 34, -42), (20, 34, -42), (20, 34, -38), (-20, 34, -38)])
    for sx in (-1, 1):
        k.hexa(p, 'dgrey', [(sx * 19, 14, -52), (sx * 21, 14, -52), (sx * 21, 14, -36), (sx * 19, 14, -36), (sx * 19, 18, -52), (sx * 21, 18, -52), (sx * 21, 34, -38), (sx * 19, 34, -38)])
    k.box(p, 'chrome', (-20, 13.5, -55), (20, 15.5, -51), bevel=0.4, flags=())
    k.crystal(p, 'brown', (4, 16, -46), 5.0, 9.0, tilt=0.6, yaw=0.3)
    # Motor hinten
    k.box(p, 'lgrey', (-12, 36, 18), (12, 46, 32))
    k.box(p, 'grille', (-12.6, 38, 20), (-12, 44, 30), bevel=0.2, flags=())
    k.poly_tube(p, 'steel', [(9, 46, 28), (9, 54, 28), (9, 56, 26)], 1.4, 8)
    for sx in (-1, 1):
        k.light(p, (sx * 13, 36, -22), 1.5, 'glass', h=2.2)
    k.box(p, 'teamc', (-6, 30, -22.6), (6, 34, -22), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Doppelbohrer (Bild 06 Mitte): graues Gestell, vorn zwei Bohrer-Aufnahmen, schwarze Schlaeuche, Kaefig in der Mitte, Mast mit Lampe
# ---------------------------------------------------------------------------------------------------------------------------------
def twindrill():
    p = k.RRPart('modrr_twindrill', S)
    k.box(p, 'dgrey', (-22, 20, -40), (22, 28, 46))
    k.box(p, 'lgrey', (-22, 28, -36), (22, 34, 44))
    for sx in (-1, 1):
        k.box(p, 'teal', (sx * 12, 26, -50), (sx * 22, 38, -34))
        k.cyl(p, 'dgrey', (sx * 17, 32, -50), 6.0, 3.0, axis='-z', sides=14)
        k.box(p, 'hazard', (sx * 12 - 0.2, 34, -50.6), (sx * 22 + 0.2, 38, -49.8), bevel=0.2, flags=())
        k.poly_tube(p, 'black', [(sx * 20, 38, -40), (sx * 26, 48, -24), (sx * 26, 46, 10), (sx * 18, 36, 30)], 1.6, 8)
        k.box(p, 'teal', (sx * 22, 22, -30), (sx * 23.5, 33, 36), flags=())
        k.light(p, (sx * 18, 38, -42), 1.6, 'glass', h=2.5)
    k.box(p, 'dgrey', (-12, 34, -24), (12, 38, 6))
    seat(p, (0, 38, -6), 8)
    cage(p, [(-12, 38, -24), (12, 38, -24), (12, 38, 6), (-12, 38, 6)], [(-8, 56, -18), (8, 56, -18), (8, 56, 2), (-8, 56, 2)], r=1.1)
    k.box(p, 'lgrey', (-14, 34, 12), (14, 50, 40))
    k.box(p, 'grille', (-10, 50, 16), (10, 50.6, 36), bevel=0.2, flags=())
    k.box(p, 'black', (-4, 50, 30), (4, 54, 38))
    k.bar(p, 'lgrey', (0, 54, 34), (0, 78, 34), 1.4, 8)
    k.box(p, 'dgrey', (-4, 76, 31), (4, 80, 37))
    k.light(p, (0, 80, 34), 1.8, 'lamp_orange', h=2.6)
    k.box(p, 'teamc', (-8, 40, 40), (8, 46, 40.8), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Zugmaschine (Bild 14): vorn Chrom-Raeumschild, brauner Kaefig, tuerkiser Aufbau, hinten Kupplung; Anhaenger mit Dreieck-Container
# ---------------------------------------------------------------------------------------------------------------------------------
def tractor():
    p = k.RRPart('modrr_tractor', S)
    k.box(p, 'dgrey', (-16, 18, -30), (16, 28, 34))
    k.box(p, 'teal', (-15, 28, 4), (15, 40, 32))
    k.box(p, 'grille', (-10, 40, 8), (10, 40.6, 28), bevel=0.2, flags=())
    seat(p, (0, 28, -10), 8)
    k.hexa(p, 'panel', [(-7, 28, -24), (7, 28, -24), (7, 28, -20), (-7, 28, -20), (-7, 33, -22.5), (7, 33, -22.5), (7, 34, -20), (-7, 34, -20)], flags=())
    cage(p, [(-14, 28, -26), (14, 28, -26), (14, 28, 4), (-14, 28, 4)], [(-9, 48, -20), (9, 48, -20), (9, 48, 0), (-9, 48, 0)], r=1.1)
    # Raeumschild (Chrom, gebogen)
    prof = [(-40 + 4 * math.sin(a / 6 * math.pi) ** 2, 12 + 22 * a / 6) for a in range(7)]
    blade = []
    for z, y in prof:
        blade.append((z, y))
    for z, y in reversed(prof):
        blade.append((z + 2.0, y))
    k.prism(p, 'chrome', blade, -22, 22, flags=())
    k.box(p, 'hazard', (-22, 34, -40.5), (22, 36, -37), bevel=0.3, flags=())   # Warnstreifen auf der Oberkante des Schilds
    for sx in (-1, 1):
        k.bar(p, 'dgrey', (sx * 12, 22, -30), (sx * 12, 20, -38), 1.8, 8)
        k.light(p, (sx * 14, 40, 30), 1.6, 'lamp_orange', h=2.4)
    k.box(p, 'dgrey', (-3, 20, 34), (3, 24, 44))
    k.cyl(p, 'lgrey', (0, 24, 42), 2.0, 2.0, sides=10)
    k.box(p, 'teamc', (-7, 32, 32), (7, 38, 32.8), bevel=0.2, flags=())
    return p


def trailer():
    # (Nutzer 10.12. 22:26 "Die dreieckigen Anhaenger etwas groesser. Die Textur mit etwas mehr Details versehen (wie die genieteten Platten
    # beim Scav-Trike), und natuerlich eine schwere Oeffnungsluke zum Laden hinten"): ~1,25-fach, Nietplatten, schwere Heckluke mit
    # Scharnieren, Riegeln und Griff
    p = k.RRPart('modrr_trailer', S)
    k.box(p, 'dgrey', (-17, 16, -40), (17, 23, 40))
    k.box(p, 'dgrey', (-2.5, 18, -58), (2.5, 23, -40))
    k.cyl(p, 'lgrey', (0, 16, -56), 3.0, 2.4, sides=10)
    k.box(p, 'yellow', (-18.5, 23, -38), (18.5, 25.5, 38), flags=())
    # Dreieck-Container (tuerkis, genietete Platten), Warnstreifen an den Seiten
    k.prism(p, 'teal', [(z, y) for (z, y) in [(-35, 25.5), (35, 25.5), (35, 28), (0, 64), (-35, 28)]], -17.5, 17.5, flags=('rivets',), side_flags=('rivets',))
    for sx in (-1, 1):
        k.hexa(p, 'hazard', [(sx * 17.5, 30, -25), (sx * 18.2, 30, -25), (sx * 18.2, 30, 25), (sx * 17.5, 30, 25),
                             (sx * 17.5, 37, -18), (sx * 18.2, 37, -18), (sx * 18.2, 37, 18), (sx * 17.5, 37, 18)], flags=())
    k.box(p, 'lgrey', (-18.5, 25.5, -2.5), (18.5, 61, 2.5))
    # schwere Heckluke (hinten = +z): dicke Platte mit Rahmen, zwei Scharniere oben, Querriegel, Griff
    k.box(p, 'dgrey', (-12, 27, 34.5), (12, 50, 37.5), bevel=0.8, flags=('rivets',))
    k.box(p, 'lgrey', (-13.5, 26, 34), (-12, 51, 38))
    k.box(p, 'lgrey', (12, 26, 34), (13.5, 51, 38))
    for sx in (-1, 1):
        k.cyl(p, 'lgrey', (sx * 7, 51.5, 36), 1.6, 5.0, axis='x', sides=10)
        k.box(p, 'black', (sx * 9 - 2, 36, 37.5), (sx * 9 + 2, 40, 39.5), bevel=0.3)
    k.bar(p, 'yellow', (-11, 38, 38.8), (11, 38, 38.8), 0.9, 8)
    k.bar(p, 'lgrey', (-3, 31, 38.8), (3, 31, 38.8), 0.7, 6)
    k.box(p, 'hazard', (-12, 25.5, 37.5), (12, 27, 38.6), flags=())
    # zwei grosse Raeder
    for sx in (-1, 1):
        prof = [(-6.0, 0.0), (-6.0, 8.5), (-5.3, 12.6), (-3.6, 14.0), (3.6, 14.0), (5.3, 12.6), (6.0, 8.5), (6.0, 0.0)]
        k.lathe(p, 'rubber', prof, (sx * 24, 14.0, 0), axis='x', sides=20, sharp=60.0)
        k.cyl(p, 'lgrey', (sx * 30, 14.0, 0), 7.2, 1.2, axis='x' if sx > 0 else '-x', sides=14)
    k.bar(p, 'dgrey', (-19, 14.0, 0), (19, 14.0, 0), 2.2, 8)
    k.light(p, (15, 23, 40), 1.4, 'lamp_red', h=1.8)
    k.light(p, (-15, 23, 40), 1.4, 'lamp_red', h=1.8)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Kipplaster (Bild 15): klein, gelb mit gruener Mulde
# ---------------------------------------------------------------------------------------------------------------------------------
def tipper():
    p = k.RRPart('modrr_tipper', S)
    k.box(p, 'dgrey', (-12, 12, -24), (12, 18, 26))
    k.box(p, 'yellow', (-12, 18, -24), (12, 30, -6))
    k.box(p, 'glass', (-10, 24, -24.6), (10, 29, -24), bevel=0.2, flags=())
    k.box(p, 'dgrey', (-12, 30, -22), (12, 32, -8))
    k.light(p, (0, 32, -15), 1.4, 'lamp_orange', h=2.0)
    # offene Mulde: Boden + vier Waende (gruen), innen dunkler Boden
    k.box(p, 'green', (-12, 18, -4), (12, 21, 26))
    k.box(p, 'dgrey', (-10, 21, -2), (10, 21.4, 24), bevel=0.1, flags=())
    k.hexa(p, 'green', [(-12, 21, -4), (12, 21, -4), (12, 21, -2), (-12, 21, -2), (-13, 32, -6), (13, 32, -6), (13, 32, -4), (-13, 32, -4)])
    k.hexa(p, 'green', [(-12, 21, 24), (12, 21, 24), (12, 21, 26), (-12, 21, 26), (-13, 30, 25), (13, 30, 25), (13, 30, 27), (-13, 30, 27)])
    for sx in (-1, 1):
        k.hexa(p, 'green', [(sx * 10, 21, -4), (sx * 12, 21, -4), (sx * 12, 21, 26), (sx * 10, 21, 26), (sx * 11, 32, -6), (sx * 13, 32, -6), (sx * 13, 30, 27), (sx * 11, 30, 27)])
    k.box(p, 'hazard', (-12.2, 19, 26.5), (12.2, 24, 27.2), bevel=0.2, flags=())
    k.box(p, 'teamc', (-6, 20, -24.6), (6, 23, -24), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Hovercraft (Bild 02/10): tuerkiser Rumpf, Kaefig-Kabine, hinten Luftschraube im Ring
# ---------------------------------------------------------------------------------------------------------------------------------
def hover():
    p = k.RRPart('modrr_hover', S)
    k.hexa(p, 'teal', [(-18, 14, -36), (18, 14, -36), (18, 14, 34), (-18, 14, 34), (-12, 24, -44), (12, 24, -44), (18, 24, 34), (-18, 24, 34)])
    k.box(p, 'lgrey', (-14, 24, -20), (14, 28, 22))
    k.hexa(p, 'hazard', [(-12, 24.2, -43), (12, 24.2, -43), (14, 24.2, -30), (-14, 24.2, -30), (-12, 25, -43), (12, 25, -43), (14, 25, -30), (-14, 25, -30)], flags=())
    seat(p, (0, 28, -6), 7)
    cage(p, [(-12, 28, -18), (12, 28, -18), (12, 28, 6), (-12, 28, 6)], [(-8, 44, -12), (8, 44, -12), (8, 44, 2), (-8, 44, 2)], r=1.0)
    k.box(p, 'glass', (-9, 30, -19), (9, 37, -18.2), bevel=0.3, flags=())
    # Luftschraube im Ring
    k.lathe(p, 'dgrey', [(-4, 15.0), (4, 15.0), (4, 13.0), (-4, 13.0), (-4, 15.0)], (0, 42, 30), axis='z', sides=24, sharp=30.0)
    k.cyl(p, 'black', (0, 42, 28), 2.5, 4.0, axis='z', sides=10)
    for a in range(3):
        ang = a * 2 * math.pi / 3
        k.box(p, 'lgrey', (-1, 42 - 1, 29.5), (1, 42 + 1, 30.5), bevel=0.2, flags=(),
              M=ep.mul(ep.M_t(0, 42, 30), ep.M_rz(ang), ep.M_t(0, 6.5, 0), ep.M_s(1.4, 6.0, 1.0), ep.M_t(0, -42, -30)))
    for sx in (-1, 1):
        k.bar(p, 'dgrey', (sx * 10, 24, 26), (sx * 10, 32, 30), 1.4, 6)
        k.light(p, (sx * 15, 24, -30), 1.4, 'glass', h=2)
    k.box(p, 'teamc', (-6, 18, 34), (6, 22, 34.8), bevel=0.2, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Mining-Laser (Bild 09): Waffe - tuerkiser Sockel mit gelben Kuehlrippen (Mount), grauer Laserlauf mit gruener Spitze (Waffe)
# ---------------------------------------------------------------------------------------------------------------------------------
def laser_mount():
    p = k.RRPart('modrr_lasermount', S)
    k.cyl(p, 'dgrey', (0, 0, 0), 9.0, 2.0, sides=16)
    k.box(p, 'teal', (-7, 2, -7), (7, 8, 7))
    for sx in (-1, 1):
        for i in range(3):
            k.box(p, 'yellow', (sx * 7, 2.6 + i * 1.8, -5), (sx * 8.4, 3.6 + i * 1.8, 5), bevel=0.15, flags=())
        k.box(p, 'lgrey', (sx * 5, 8, -3), (sx * 7, 14, 3))
    k.connector(p, 0, 11, 0)
    return p


def laser_gun():
    p = k.RRPart('modrr_laser', S)
    k.box(p, 'lgrey', (-4.6, -3, -6), (4.6, 3, 6))
    k.cyl(p, 'dgrey', (0, 0, -6), 3.2, 14.0, axis='-z', sides=12)
    for z in (-9, -12, -15):
        k.cyl(p, 'yellow', (0, 0, z), 3.8, 1.0, axis='-z', sides=12)
    k.cyl(p, 'lgrey', (0, 0, -20), 2.4, 3.0, axis='-z', sides=10)
    k.cyl(p, 'glass', (0, 0, -23), 1.6, 1.4, axis='-z', sides=10)
    k.box(p, 'black', (-3, 3, 0), (3, 5, 6))
    k.connector(p, 0, 0, -24.5)
    return p


PARTS = {
    'tracks': (tracks, 'page-2950-modrrtracks', 'data/base/components/prop/modrr_tracks.pie', 512),
    'wheels': (wheels, 'page-2951-modrrwheels', 'data/base/components/prop/modrr_wheels.pie', 512),
    'hoverskirt': (hoverskirt, 'page-2952-modrrhoverskirt', 'data/base/components/prop/modrr_hoverskirt.pie', 256),
    'drill': (drill_part, 'page-2953-modrrdrill', 'data/base/components/bodies/modrr_drill.pie', 256),
    'raredish': (raredish_part, 'page-2954-modrrraredish', 'data/base/components/bodies/modrr_raredish.pie', 256),
    'grinder': (grinder, 'page-2955-modrrgrinder', 'data/base/components/bodies/modrr_grinder.pie', 512),
    'crusher': (crusher, 'page-2956-modrrcrusher', 'data/base/components/bodies/modrr_crusher.pie', 512),
    'loader': (loader, 'page-2957-modrrloader', 'data/base/components/bodies/modrr_loader.pie', 512),
    'twindrill': (twindrill, 'page-2958-modrrtwindrill', 'data/base/components/bodies/modrr_twindrill.pie', 512),
    'tractor': (tractor, 'page-2959-modrrtractor', 'data/base/components/bodies/modrr_tractor.pie', 512),
    'trailer': (trailer, 'page-2960-modrrtrailer', 'data/base/components/bodies/modrr_trailer.pie', 1024),
    'tipper': (tipper, 'page-2961-modrrtipper', 'data/base/components/bodies/modrr_tipper.pie', 256),
    'hover': (hover, 'page-2962-modrrhover', 'data/base/components/bodies/modrr_hover.pie', 512),
    'lasermount': (laser_mount, 'page-2963-modrrlasermount', 'data/base/components/weapons/modrr_lasermount.pie', 256),
    'laser': (laser_gun, 'page-2964-modrrlaser', 'data/base/components/weapons/modrr_laser.pie', 256),
}


def main():
    for name, (fn, page, out, atlas) in PARTS.items():
        if ONLY and name not in ONLY:
            continue
        part = fn()
        k.build_and_write(part, ROOT, page, out, atlas=atlas, ground=0.0 if out.find('/prop/') >= 0 or name in ('trailer',) else None)


if __name__ == '__main__':
    main()
