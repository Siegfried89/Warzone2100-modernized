#!/usr/bin/env python3
"""burrow_gen.py - Bohrkopf des Grabepanzers (Collapse Protocol).

Nutzer 11.12. 03:54: "einen Grabepanzer (aehnlich wie in command and conquer) der sich in den Boden eingraben kann (an der Oberflaeche), aber
AUCH mit einem speziellen Befehl in den Untergrund graben kann".

Eigenes Modell: grosser gerillter Bohrkegel (Chrom, gewundene Schneidkanten) mit drei Hartmetall-Schneiden, Lagerkragen mit Kuehlrippen,
Hydraulik-Stuetzen nach hinten und Schuttleitblechen; Teamfarbe am Kragen. Achse nach vorn (-z), Ansatz bei z = 0, Spitze bei z = -LEN.
Die Engine setzt ihn vorn an den Rumpf (Groesse nach der Rumpfbreite) und dreht ihn beim Graben (src/modburrow.cpp).

Ausgabe: data/base/components/prop/modburrowdrill.pie, data/base/modtex/page-2991*
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ep = k.ep
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
LEN, R = 26.0, 9.0


def build():
    p = k.RRPart('modburrowdrill', 3.0)
    # Bohrkegel (gerillter Chrom) - Achse -z
    k.drill(p, (0.0, 0.0, -3.5), LEN - 3.5, R, axis='-z', turns=8, sides=24)
    # drei Hartmetall-Schneiden laengs am Kegel (schraeg, dunkel)
    for i in range(3):
        a = i * 2 * math.pi / 3
        ca, sa = math.cos(a), math.sin(a)
        def P(r, z, w):
            return (ca * r - sa * w, sa * r + ca * w, z)
        pts = [P(R * 0.95, -4.5, -0.5), P(R * 0.95, -4.5, 0.5), P(R * 0.25, -LEN + 2.0, 0.3), P(R * 0.25, -LEN + 2.0, -0.3),
               P(R * 1.15, -5.0, -0.5), P(R * 1.15, -5.0, 0.5), P(R * 0.32, -LEN + 2.4, 0.3), P(R * 0.32, -LEN + 2.4, -0.3)]
        k.hexa(p, 'gunmetal', pts, flags=('edge',))
    # Lagerkragen mit Kuehlrippen und Teamfarbe
    k.lathe(p, 'gunplate', [(0.0, R * 1.05), (1.2, R * 1.18), (2.6, R * 1.18), (3.6, R * 0.95)], (0.0, 0.0, 0.0), axis='-z', sides=24,
            flags=('edge',))
    for j in range(5):
        z = 0.4 + j * 0.6
        k.lathe(p, 'steel', [(0.0, R * 1.18), (0.22, R * 1.3), (0.44, R * 1.18)], (0.0, 0.0, -z), axis='-z', sides=24)
    k.lathe(p, 'teamc', [(0.0, R * 1.0), (0.9, R * 1.0)], (0.0, 0.0, 0.6), axis='z', sides=24)
    # Hydraulik-Stuetzen nach hinten (zum Rumpf) und Schuttleitbleche seitlich
    for s in (-1, 1):
        k.bar(p, 'steel', (s * R * 0.8, -R * 0.55, 0.5), (s * R * 0.5, -R * 0.75, 6.0), 0.9, sides=8)
        k.bar(p, 'chrome', (s * R * 0.65, -R * 0.65, 3.0), (s * R * 0.52, -R * 0.74, 6.2), 0.5, sides=8)
        k.hexa(p, 'gunmetal', [(s * R * 1.0, -R * 0.4, 1.0), (s * R * 1.0 + s * 0.8, -R * 0.4, 1.0), (s * R * 1.0 + s * 0.8, -R * 0.4, 6.0),
                               (s * R * 1.0, -R * 0.4, 6.0),
                               (s * R * 1.0, R * 0.5, 1.6), (s * R * 1.0 + s * 0.8, R * 0.5, 1.6), (s * R * 1.0 + s * 0.8, R * 0.5, 6.0),
                               (s * R * 1.0, R * 0.5, 6.0)], flags=('rivets',))
    # Warnlampe oben am Kragen
    k.light(p, (0.0, R * 1.2, 1.4), 0.8, kind='lamp_orange')
    return p


def main():
    part = build()
    k.build_and_write(part, ROOT, 'page-2991', os.path.join('data', 'base', 'components', 'prop', 'modburrowdrill.pie'), atlas=512, maxd=8.0,
                      tc=True, ground=None, stride=2)


if __name__ == '__main__':
    main()
