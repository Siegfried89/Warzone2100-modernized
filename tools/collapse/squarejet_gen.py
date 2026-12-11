#!/usr/bin/env python3
"""squarejet_gen.py - quadratische Duesen-Gondeln als VTOL-Antrieb (Collapse Protocol).

Nutzer 11.12. 03:54: "Quadratische Duesenantriebe (schaue dir dazu das UEF gunship supreme commaner Gunship genau an. So sollen sie aussehen)"

Eigenes Modell nach dem Vorbild der kantigen UEF-Kampfhubschrauber-Triebwerke (nachgebaut, nichts uebernommen): je Seite eine rechteckige
Mantelstrom-Gondel an einem kraeftigen Ausleger - vorn ein vergitterter Lufteinlass, oben Panzerplatten mit Teamfarbe, unten ein Kasten mit
schraeg gestellten Leitschaufeln (der Schub geht nach unten), hinten eine rechteckige Schubduese mit glühendem Inneren, Positionslichter.
Helles Militaergrau mit geraden Plattenfugen und Nieten, dunkle Stahlteile.
Die Grundform (Gondeln bei x = +-XC) wird beim Laden je Rumpf an dessen Seiten gesetzt und mit ihm skaliert (src/modtrackvar.cpp, pods).

Ausgabe: data/base/components/prop/modsqjet_m.pie, data/base/modtex/page-2990*
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ep = k.ep
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))

XC = 24.0          # Gondelmitte (je Seite)
PW, PH, PL = 13.0, 11.0, 30.0   # Breite, Hoehe, Laenge der Gondel
YC = 0.0           # Gondelmitte in der Hoehe
INNER = 9.0        # bis hier reicht der Ausleger nach innen (dort sitzt der Rumpf)


def pod(p, s):
    x = s * XC
    x0, x1 = x - PW / 2, x + PW / 2
    y0, y1 = YC - PH / 2, YC + PH / 2
    z0, z1 = -PL / 2, PL / 2
    # Hauptkoerper
    k.box(p, 'uefplate', (x0, y0 + 2.5, z0 + 3.0), (x1, y1, z1 - 4.0), bevel=1.0, flags=('rivets',))
    # Bug: schraeger Einlasskasten mit Gitter
    k.hexa(p, 'uefplate', [(x0, y0 + 2.5, z0), (x1, y0 + 2.5, z0), (x1, y0 + 2.5, z0 + 3.0), (x0, y0 + 2.5, z0 + 3.0),
                           (x0 + 0.6, y1 - 1.2, z0 + 1.2), (x1 - 0.6, y1 - 1.2, z0 + 1.2), (x1, y1, z0 + 3.0), (x0, y1, z0 + 3.0)],
           flags=('edge',))
    k.box(p, 'grille', (x0 + 1.2, y0 + 3.4, z0 - 0.15), (x1 - 1.2, y1 - 2.2, z0 + 0.6), bevel=0.25, flags=())
    # obere Panzerplatte mit Teamfarbe (schmal, erwachsen)
    k.prism(p, 'uefplate', [(-(z0 + 4.0), y1), (-(z1 - 6.0), y1), (-(z1 - 7.5), y1 + 1.6), (-(z0 + 6.0), y1 + 1.6)], x0 + 0.8, x1 - 0.8,
            flags=('rivets',))
    k.box(p, 'teamc', (x0 + 3.6, y1 + 1.5, z0 + 7.0), (x1 - 3.6, y1 + 1.9, z1 - 10.0), bevel=0.15, flags=())
    # Unterteil: Leitschaufel-Kasten (Schub nach unten), Schaufeln schraeg nach hinten
    k.box(p, 'gunmetal', (x0 + 0.4, y0, z0 + 4.0), (x1 - 0.4, y0 + 2.6, z1 - 5.0), bevel=0.4, flags=('edge',))
    n = 7
    for i in range(n):
        zc = z0 + 5.5 + i * (PL - 12.0) / (n - 1)
        k.hexa(p, 'steel', [(x0 + 1.0, y0 - 0.2, zc - 0.25), (x1 - 1.0, y0 - 0.2, zc - 0.25), (x1 - 1.0, y0 - 0.2, zc + 0.35),
                            (x0 + 1.0, y0 - 0.2, zc + 0.35),
                            (x0 + 1.0, y0 + 1.6, zc + 0.9), (x1 - 1.0, y0 + 1.6, zc + 0.9), (x1 - 1.0, y0 + 1.6, zc + 1.4),
                            (x0 + 1.0, y0 + 1.6, zc + 1.4)], flags=())
    # Gluehen zwischen den Schaufeln (sieht man von unten)
    k.box(p, 'lamp_orange', (x0 + 1.4, y0 + 1.7, z0 + 5.0), (x1 - 1.4, y0 + 1.9, z1 - 6.0), bevel=0.05, flags=())
    # Heck: rechteckige Schubduese mit Kragen und gluehendem Inneren
    k.hexa(p, 'gunmetal', [(x0 + 0.5, y0 + 2.8, z1 - 4.0), (x1 - 0.5, y0 + 2.8, z1 - 4.0), (x1 - 1.3, y0 + 3.6, z1), (x0 + 1.3, y0 + 3.6, z1),
                           (x0 + 0.5, y1 - 0.4, z1 - 4.0), (x1 - 0.5, y1 - 0.4, z1 - 4.0), (x1 - 1.3, y1 - 1.4, z1), (x0 + 1.3, y1 - 1.4, z1)],
           flags=('edge',))
    k.box(p, 'lamp_blue', (x0 + 2.4, y0 + 4.6, z1 - 0.3), (x1 - 2.4, y1 - 2.6, z1 + 0.05), bevel=0.05, flags=())
    k.box(p, 'lamp_orange', (x0 + 3.4, y0 + 5.4, z1 - 0.1), (x1 - 3.4, y1 - 3.4, z1 + 0.12), bevel=0.05, flags=())
    # Ausleger zum Rumpf: kantiger Traeger mit Strebe darunter
    xi = s * INNER
    xa = x0 if s > 0 else x1
    k.hexa(p, 'uefplate', [(min(xi, xa), YC - 1.6, -5.0), (max(xi, xa), YC - 1.6, -5.0), (max(xi, xa), YC - 1.6, 5.0), (min(xi, xa), YC - 1.6, 5.0),
                           (min(xi, xa), YC + 2.4, -4.0), (max(xi, xa), YC + 2.4, -4.0), (max(xi, xa), YC + 2.4, 4.0), (min(xi, xa), YC + 2.4, 4.0)],
           flags=('rivets',))
    k.bar(p, 'steel', (xi, YC - 4.5, 0.0), (xa, y0 + 3.0, 0.0), 0.8, sides=8)
    # Drehgelenk am Ausleger (die Gondel ist schwenkbar gebaut)
    k.lathe(p, 'gunmetal', [(-1.2, 0.0), (-1.2, 3.4), (-0.6, 4.0), (0.6, 4.0), (1.2, 3.4), (1.2, 0.0)], (xa - s * 0.9, YC + 0.4, 0.0), axis='x',
            sides=14)
    # Positionslichter (rot links, gruen-blau rechts wie Flugzeuge) und Antenne
    k.light(p, (x + s * (PW / 2 - 1.2), y1 + 0.2, z0 + 4.5), 0.55, kind='lamp_red' if s < 0 else 'lamp_blue')
    k.bar(p, 'steel', (x - s * 3.0, y1 + 1.6, z1 - 9.0), (x - s * 3.0, y1 + 6.5, z1 - 10.5), 0.22, sides=6)


def build():
    p = k.RRPart('modsqjet', 3.5)
    for s in (-1, 1):
        pod(p, s)
    return p


def main():
    part = build()
    k.build_and_write(part, ROOT, 'page-2990', os.path.join('data', 'base', 'components', 'prop', 'modsqjet_m.pie'), atlas=1024, maxd=12.0,
                      tc=True, ground=None, stride=2)


if __name__ == '__main__':
    main()
