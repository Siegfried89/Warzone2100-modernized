"""station_gen.py - ferne Raumstationen und Satelliten fuer den Hochorbit (Collapse Protocol).

Nutzer 11.12. 19:02: "In der Ferne im Hochorbit sieht man sich drehende schwebende Raumstationen und satelliten (satelliten sind bei
nacht auch sichtbar vom Orbit)". Eigene Modelle im Stil der UEF-Bauten aus Supreme Commander (nachgebaut, nichts uebernommen):
helle Militaerplatten mit Fugen und Nieten, dunkles Geschuetzmetall an Gelenken und Streben, Warnstreifen an den Andockstellen,
leuchtende Fensterbaender (blau) und Positionslichter.

  modstation1.pie  Ringstation: Nabe mit Andockholm, Wohnring (Halbmesser 140) an vier Speichen, Fensterband, zwei Solarfluegel,
                   Antennenschuessel; Drehachse = y
  modstation2.pie  Werft-/Dockstation: langer Rumpf (Achse z) mit Dockrahmen, Kugeltanks, Kuehlrippen, Fensterreihen
  modsatellite1.pie Satellit: Geraetekasten, zwei Solarfluegel, Schuessel, Positionslicht

Ausgabe: data/base/features/modstation1.pie, modstation2.pie, modsatellite1.pie; data/base/modtex/page-2997*, page-2998*, page-2999*
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))


def torus(p, mat, R, r0, y=0.0, sides=48, seg=12, flags=()):
    prof = [(y + r0 * math.sin(2 * math.pi * i / seg), R + r0 * math.cos(2 * math.pi * i / seg)) for i in range(seg + 1)]
    k.lathe(p, mat, prof, (0, 0, 0), axis='y', sides=sides, flags=flags)


def solar_wing(p, x0, x1, y, zc, w, mat='solar'):
    k.box(p, mat, (x0, y - 0.8, zc - w / 2), (x1, y + 0.8, zc + w / 2), bevel=0.3, flags=('edge',))
    # Rahmen und Mittelholm
    k.box(p, 'gunmetal', (x0, y - 1.4, zc - 1.2), (x1, y + 1.4, zc + 1.2), bevel=0.3)
    for t in (0.25, 0.5, 0.75):
        xm = x0 + (x1 - x0) * t
        k.box(p, 'gunmetal', (xm - 0.8, y - 1.1, zc - w / 2), (xm + 0.8, y + 1.1, zc + w / 2), bevel=0.2)


def station1():
    p = k.RRPart('modstation1', 4.0)
    # Nabe und Andockholm
    k.lathe(p, 'uefplate', [(-70, 0.0), (-68, 14), (-55, 24), (55, 24), (68, 14), (70, 0.0)], (0, 0, 0), axis='y', sides=28, flags=('rivets',))
    k.lathe(p, 'windows', [(-30, 24.4), (-26, 24.6), (26, 24.6), (30, 24.4)], (0, 0, 0), axis='y', sides=28)
    k.lathe(p, 'gunmetal', [(70, 9), (160, 9), (162, 6), (170, 6)], (0, 0, 0), axis='y', sides=16)
    k.lathe(p, 'gunmetal', [(-70, 9), (-160, 9), (-162, 6), (-170, 6)], (0, 0, 0), axis='y', sides=16)
    k.lathe(p, 'hazard', [(150, 9.4), (156, 9.4)], (0, 0, 0), axis='y', sides=16)
    k.lathe(p, 'hazard', [(-150, 9.4), (-156, 9.4)], (0, 0, 0), axis='y', sides=16)
    # Wohnring mit Fensterband und Gelenkringen
    torus(p, 'uefplate', 140, 14, flags=('rivets',))
    k.lathe(p, 'windows', [(-5, 154.4), (5, 154.4)], (0, 0, 0), axis='y', sides=48)
    for q in range(8):
        a = q * math.pi / 4
        c, s = math.cos(a), math.sin(a)
        k.box(p, 'gunmetal', (-6, -16, -6), (6, 16, 6), bevel=1.0, M=k.ep.mul(k.ep.M_t(140 * c, 0, 140 * s), k.ep.M_ry(-a)))
    # vier Speichen
    for q in range(4):
        a = q * math.pi / 2 + math.pi / 4
        M = k.ep.M_ry(-a)
        k.box(p, 'gunplate', (24, -5, -5), (128, 5, 5), bevel=1.2, M=M, flags=('edge',))
        k.box(p, 'grille', (60, -5.6, -5.6), (96, 5.6, 5.6), bevel=0.8, M=M)
    # Solarfluegel an den Holmenden
    for sy in (-1, 1):
        y = sy * 120
        solar_wing(p, 12, 120, y, 0, 46)
        solar_wing(p, -120, -12, y, 0, 46)
    # Antennenschuessel oben
    k.lathe(p, 'steel', [(172, 0.0), (175, 14), (178, 22)], (0, 0, 0), axis='y', sides=24)
    k.lathe(p, 'lamp_red', [(184, 0.0), (184, 1.6), (187, 0.0)], (0, 0, 0), axis='y', sides=8)
    return p


def station2():
    p = k.RRPart('modstation2', 4.0)
    # Rumpf (Achse z)
    k.lathe(p, 'uefplate', [(-180, 0.0), (-176, 20), (-150, 32), (120, 32), (150, 22), (160, 0.0)], (0, 0, 0), axis='z', sides=24, flags=('rivets',))
    for zz in (-110, -60, -10, 40, 90):
        k.lathe(p, 'windows', [(zz, 32.4), (zz + 3, 32.6), (zz + 18, 32.6), (zz + 21, 32.4)], (0, 0, 0), axis='z', sides=24)
    # Dockrahmen (offenes Gestell) seitlich
    for sx in (-1, 1):
        x = sx * 78
        for zz in (-140, -40, 60):
            k.box(p, 'gunplate', (x - 4, -40, zz - 4), (x + 4, 40, zz + 4), bevel=1.0, flags=('edge',))
        k.box(p, 'gunmetal', (x - 3, 36, -144), (x + 3, 42, 64), bevel=0.8)
        k.box(p, 'gunmetal', (x - 3, -42, -144), (x + 3, -36, 64), bevel=0.8)
        k.box(p, 'hazard', (x - 4.5, -6, -144), (x + 4.5, 6, -132), bevel=0.5)
        k.box(p, 'gunplate', (min(x, sx * 32), -6, -20), (max(x, sx * 32), 6, -4), bevel=1.0)
    # Kugeltanks
    for zz in (-120, -70):
        for sy in (-1, 1):
            k.lathe(p, 'steel', [(-16, 0.0), (-12, 10), (0, 16), (12, 10), (16, 0.0)], (0, sy * 46, zz), axis='z', sides=16)
    # Kuehlrippen hinten
    for i in range(6):
        a = i * math.pi / 3
        k.box(p, 'ribbed', (30, -2, 100), (70, 2, 150), bevel=0.4, M=k.ep.M_rz(a))
    # Brueckenaufbau mit Fenstern und Positionslichtern
    k.box(p, 'uefplate', (-14, 30, -160), (14, 46, -120), bevel=2.0, flags=('edge',))
    k.box(p, 'windows', (-12, 40, -161), (12, 44, -150), bevel=0.4)
    k.lathe(p, 'lamp_red', [(0, 0.0), (0, 2.0), (3, 0.0)], (-82, 44, 64), axis='y', sides=8)
    k.lathe(p, 'lamp_white', [(0, 0.0), (0, 2.0), (3, 0.0)], (82, 44, 64), axis='y', sides=8)
    return p


def satellite1():
    p = k.RRPart('modsatellite1', 1.0)
    k.box(p, 'uefplate', (-6, -6, -9), (6, 6, 9), bevel=0.8, flags=('edge', 'rivets'))
    k.box(p, 'hazard', (-6.3, -2, 7), (6.3, 2, 9.2), bevel=0.2)
    for sx in (-1, 1):
        x0, x1 = (6, 46) if sx > 0 else (-46, -6)
        solar_wing(p, x0, x1, 0, 0, 14)
    k.lathe(p, 'steel', [(0, 0.0), (3, 6), (5, 9)], (0, 6, 0), axis='y', sides=18)
    k.cyl(p, 'gunmetal', (0, 0, -9), 1.0, 8, axis='z', sides=8)
    k.lathe(p, 'lamp_red', [(0, 0.0), (0, 1.4), (2, 0.0)], (0, -8, 0), axis='y', sides=8)
    return p


def main():
    k.build_and_write(station1(), ROOT, 'page-2997', os.path.join('data', 'base', 'features', 'modstation1.pie'), atlas=1024, maxd=60.0,
                      tc=False, ground=None, stride=2)
    k.build_and_write(station2(), ROOT, 'page-2998', os.path.join('data', 'base', 'features', 'modstation2.pie'), atlas=1024, maxd=60.0,
                      tc=False, ground=None, stride=2)
    k.build_and_write(satellite1(), ROOT, 'page-2999', os.path.join('data', 'base', 'features', 'modsatellite1.pie'), atlas=512, maxd=12.0,
                      tc=False, ground=None, stride=1)


if __name__ == '__main__':
    main()
