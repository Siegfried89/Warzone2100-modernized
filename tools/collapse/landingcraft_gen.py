#!/usr/bin/env python3
"""landingcraft_gen.py - Landungsboot (Collapse Protocol).

Nutzer 11.12. 03:54: "Neue Einheit: Higgins Boot-like Landungsboote (aber in scifi). Platz fuer 30 sehr eng aneinanderstehende
Infanteristen oder wieviel? Cyborgs."

Eigenes Modell nach dem Vorbild der Higgins-Boote, in Scifi (gepanzerte, leicht ausgestellte Bordwaende mit Plattenfugen und Nieten,
Bugrampe mit Warnstreifen und Rippen, offener Truppenraum mit Riffelblech-Deck, erhoehtes Heck mit Steuerkuppel (dunkle Sehschlitze),
Lueftungsgittern, Antenne, Positionslichtern, zwei Wasserstrahl-Duesen). Teamfarbe nur als Band oben an den Bordwaenden (erwachsen,
nicht bunt). Wasserlinie y = 0, der Rumpf reicht darunter (vom Wasser verdeckt). Vorn = -z.
Truppenraum: 3 nebeneinander x 10 hintereinander (x -9/0/+9, z -49 .. +32) - Sitzplaetze in src/modapc.cpp (30 Plaetze,
Infanterie und Cyborgs; Einsteigen: Infanterie aufs Boot klicken - sie wartet am Ufer und steigt ein; Absteigen ueber die Bugrampe aufs
Ufer voraus).
Anschluss 1 = Waffe auf dem Heckaufbau (nach vorn).

Ausgabe: data/base/components/bodies/modlandingcraft.pie, data/base/modtex/page-2987*.png (+ Teamfarben-Maske)
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))

XW = 20.0          # halbe Breite unten (Bordwand innen)
XF = 21.6          # halbe Breite oben (ausgestellt)
WT = 2.2           # Wanddicke
DECK = 3.0         # Deck des Truppenraums
TOP = 20.0         # Oberkante der Bordwand
ZB, ZS = -55.0, 58.0   # Bug (Rampengelenk) / Heck
ZH = 40.0          # Beginn des Heckaufbaus


def hull(p):
    # Unterwasserschiff: V-Boden (Kiel mittig, Knicke an den Seiten), am Bug flach zur Rampe ansteigend; darueber das Deck
    yk, yc = -6.0, -2.0                       # Kiel / Knick (Seite)
    k.ep.extrude(p, 'dgrey', [(-XW, DECK), (XW, DECK), (XW, yc), (0.0, yk), (-XW, yc)], ZS - (-38.0),
                 k.ep.M_t(0.0, 0.0, (ZS + (-38.0)) / 2), side_mat='dgrey', flags=('rivets',))
    zf = ZB - 1.0
    for (xa, xb, ya, yb) in ((-XW, 0.0, yc, yk), (0.0, XW, yk, yc)):
        ya_f = 1.2 if xa < 0 else 0.6; yb_f = 0.6 if xa < 0 else 1.2
        k.hexa(p, 'dgrey', [(xa, ya_f, zf), (xb, yb_f, zf), (xb, yb, -38.0), (xa, ya, -38.0),
                            (xa, DECK, zf), (xb, DECK, zf), (xb, DECK, -38.0), (xa, DECK, -38.0)], flags=('rivets',))
    # (rr_kit.prism: Profil-z wird gespiegelt -> -z uebergeben)
    k.prism(p, 'deck', [(-ZH, DECK), (-ZB, DECK), (-ZB, DECK + 0.4), (-ZH, DECK + 0.4)], -XW + WT, XW - WT, flags=())
    # Bordwaende: leicht ausgestellt (oben breiter), unten dunkel mit Nieten, oben ein Band Teamfarbe
    for s in (-1, 1):
        xi, xo, xo2 = s * (XW - WT), s * XW, s * XF
        y_tc = TOP - 4.5
        # unterer Teil (Stahl) und oberes Band (Teamfarbe) als Sechsflaechner
        for (ya, yb, mat, fl) in ((-5.0, y_tc, 'dgrey', ('rivets',)), (y_tc, TOP, 'teamc', ())):
            fa = (ya + 5.0) / (TOP + 5.0); fb = (yb + 5.0) / (TOP + 5.0)
            xa, xb = xo + (xo2 - xo) * fa, xo + (xo2 - xo) * fb
            za0, zb0 = ZB - 0.8, ZS
            P = [(min(xi, xa), ya, za0), (max(xi, xa), ya, za0), (max(xi, xa), ya, zb0), (min(xi, xa), ya, zb0),
                 (min(xi, xb), yb, za0), (max(xi, xb), yb, za0), (max(xi, xb), yb, zb0), (min(xi, xb), yb, zb0)]
            k.hexa(p, mat, P, flags=fl)
        # schraeges Panzerband (bricht die glatte Seite) und unten einzelne Panzerplatten mit Fugen
        lo, hi = min(s * XF, s * (XF + 1.4)), max(s * XF, s * (XF + 1.4))
        k.hexa(p, 'dgrey', [(min(s * (XF - 0.2), s * (XF + 0.2)), 8.5, ZB + 1.0), (max(s * (XF - 0.2), s * (XF + 0.2)), 8.5, ZB + 1.0),
                            (max(s * (XF - 0.2), s * (XF + 0.2)), 8.5, ZS - 1.0), (min(s * (XF - 0.2), s * (XF + 0.2)), 8.5, ZS - 1.0),
                            (lo, 11.5, ZB + 1.0), (hi, 11.5, ZB + 1.0), (hi, 11.5, ZS - 1.0), (lo, 11.5, ZS - 1.0)], flags=())
        for z0 in range(-50, 50, 17):
            z1 = min(z0 + 15.5, ZS - 2.0)
            xo1 = s * (XW + 0.55)
            k.box(p, 'dgrey', (min(s * XW, xo1) - (0.0 if s > 0 else 0.0), -1.5, z0), (max(s * XW, xo1), 7.0, z1), bevel=0.35, flags=('rivets',))
        # Scheuerleiste aussen und Haltegriffe/Ringe
        k.bar(p, 'steel', (s * (XF - 0.4), 6.0, ZB + 2.0), (s * (XF - 0.4), 6.0, ZS - 2.0), 0.9, 8)
        for z in (-36.0, -12.0, 12.0, 34.0):
            k.box(p, 'steel', (s * (XF - 0.2) - 0.5, TOP - 2.5, z - 2.0), (s * (XF - 0.2) + 0.5, TOP - 1.5, z + 2.0), bevel=0.2, flags=())
        # Spanten innen (Rippen an der Bordwand, im Truppenraum sichtbar)
        for z in range(-48, 40, 11):
            k.box(p, 'dgrey', (xi - s * 0.8, DECK, z - 0.6), (xi, TOP - 0.6, z + 0.6), bevel=0.2, flags=())
        # Kappe der Bordwand
        k.box(p, 'steel', (min(xi, s * XF) - 0.1, TOP - 0.2, ZB - 0.8), (max(xi, s * XF) + 0.1, TOP + 0.6, ZH), bevel=0.25, flags=())


def ramp(p):
    # Bugrampe (hochgeklappt, leicht nach vorn geneigt): Platte mit Rippen innen, Warnstreifen oben, Scharniere unten
    y0, y1 = DECK - 0.5, TOP + 1.2
    z0, z1 = ZB - 1.0, ZB - 5.0                 # unten / oben (nach vorn geneigt)
    t = 2.4
    xa, xb = -(XW - 0.2), XW - 0.2
    P = [(xa, y0, z0 - t), (xb, y0, z0 - t), (xb, y0, z0), (xa, y0, z0), (xa, y1, z1 - t), (xb, y1, z1 - t), (xb, y1, z1), (xa, y1, z1)]
    k.hexa(p, 'teamc', P, flags=('rivets',))
    # Warnstreifen an der Oberkante (aussen)
    k.box(p, 'hazard', (xa + 0.3, y1 - 2.4, z1 - t - 0.4), (xb - 0.3, y1 + 0.1, z1 - t + 0.3), bevel=0.15, flags=())
    # Rippen aussen (quer) und Laengsrippen innen
    for f in (0.22, 0.5, 0.78):
        y = y0 + (y1 - y0) * f; z = z0 + (z1 - z0) * f
        k.box(p, 'dgrey', (xa + 1.0, y - 0.6, z - t - 0.9), (xb - 1.0, y + 0.6, z - t + 0.1), bevel=0.25, flags=())
    for x in (-12.0, -4.0, 4.0, 12.0):
        k.box(p, 'dgrey', (x - 0.6, y0 + 1.0, z0 + 0.0), (x + 0.6, y1 - 1.5, z0 + 0.9), bevel=0.2, flags=())
    # Scharniere
    for x in (-14.0, -5.0, 5.0, 14.0):
        k.cyl(p, 'steel', (x - 1.6, y0 + 0.8, z0 - 1.2), 1.1, 3.2, axis='x', sides=10)
    # seitliche Bugwangen (verbinden Bordwand und Rampe)
    for s in (-1, 1):
        lo, hi = min(s * XW - s * 0.1, s * XF), max(s * XW - s * 0.1, s * XF)
        k.hexa(p, 'dgrey', [(lo, -1.0, ZB - 1.0), (hi, -1.0, ZB - 1.0), (hi, -1.0, ZB + 2.0), (lo, -1.0, ZB + 2.0),
                            (lo, TOP, ZB - 1.0), (hi, TOP, ZB - 1.0), (hi, TOP, ZB + 2.0), (lo, TOP, ZB + 2.0)], flags=('rivets',))


def stern(p):
    # Heckaufbau: Maschinenraum + Steuerstand, gepanzert, mit Kuppel
    k.box(p, 'dgrey', (-XW, DECK, ZH), (XW, TOP + 4.0, ZS), bevel=0.9, flags=('rivets',))
    k.box(p, 'teamc', (-XW - 0.1, TOP - 0.5, ZH - 0.1), (XW + 0.1, TOP + 1.6, ZS + 0.1), bevel=0.5, flags=())
    # Schott zum Truppenraum mit Tuer
    k.box(p, 'steel', (-4.5, DECK, ZH - 0.6), (4.5, DECK + 14.0, ZH), bevel=0.3, flags=())
    k.box(p, 'darkglass', (-2.5, DECK + 9.5, ZH - 0.8), (2.5, DECK + 12.0, ZH - 0.5), bevel=0.2, flags=())
    # Steuerkuppel mit Sehschlitzen
    yk = TOP + 4.0
    k.lathe(p, 'dgrey', [(0.0, 7.5), (2.5, 7.4), (4.5, 6.4), (5.6, 4.2), (6.0, 0.0)], (6.0, yk, 50.0), axis='y', sides=18, sharp=35.0)
    for i in range(5):
        a = math.radians(-60 + i * 30)
        cx, cz = 6.0 + math.sin(a) * 7.2, 50.0 - math.cos(a) * 7.2
        k.box(p, 'darkglass', (cx - 1.3, yk + 2.4, cz - 0.4), (cx + 1.3, yk + 3.4, cz + 0.4), bevel=0.15, flags=())
    # Lueftungsgitter der Maschinen, Auspuff
    for x in (-12.0, -6.0):
        k.box(p, 'grille', (x - 2.2, TOP + 4.0, 44.0), (x + 2.2, TOP + 4.6, 55.0), bevel=0.3, flags=())
    for x in (-15.0, -10.0):
        k.cyl(p, 'steel', (x, TOP + 4.0, 56.0), 1.2, 5.0, sides=10)
        k.cyl(p, 'black', (x, TOP + 9.0, 56.0), 1.0, 0.3, sides=10)
    # Antenne, Positionslichter (rot links, weiss rechts, Topplicht)
    k.bar(p, 'steel', (14.0, TOP + 4.0, 55.0), (14.0, TOP + 22.0, 55.0), 0.35, 6)
    k.light(p, (14.0, TOP + 22.0, 55.0), 0.6, 'lamp_white', h=0.9)
    k.light(p, (-XF - 0.2, TOP - 3.0, 44.0), 0.8, 'lamp_red', h=1.0)
    k.light(p, (XF + 0.2, TOP - 3.0, 44.0), 0.8, 'lamp_white', h=1.0)
    # Waffenring auf dem Heckaufbau vorn (Anschluss)
    k.cyl(p, 'steel', (0.0, TOP + 4.0, 43.5), 3.6, 0.8, sides=16)
    k.connector(p, 0.0, TOP + 4.8, 43.5)
    # Wasserstrahl-Duesen am Heck (unter Wasser, oben sichtbar die Gehaeuse)
    for x in (-9.0, 9.0):
        k.lathe(p, 'steel', [(0.0, 3.2), (3.0, 3.0), (5.0, 2.4), (5.6, 2.0)], (x, 0.5, ZS), axis='z', sides=14, sharp=40.0)
        k.cyl(p, 'black', (x, 0.5, ZS + 5.6), 1.9, 0.3, axis='z', sides=12)
        k.box(p, 'dgrey', (x - 3.6, 2.6, ZS - 1.0), (x + 3.6, 6.5, ZS + 3.0), bevel=0.5, flags=())
    # Seiten-Sponsons (Scifi: Steuerduesen-Gondeln an den Heckecken) mit Ansauggittern und Duesenring
    for sx in (-1, 1):
        x = sx * (XF + 2.6)
        k.lathe(p, 'dgrey', [(0.0, 0.0), (0.2, 2.6), (4.0, 3.4), (16.0, 3.4), (19.0, 2.8), (20.0, 2.2)], (x, 6.0, 36.0), axis='z', sides=14, sharp=35.0)
        k.cyl(p, 'black', (x, 6.0, 56.0), 2.0, 0.4, axis='z', sides=12)
        k.box(p, 'grille', (x - sx * 0.2 - 1.6, 9.0, 41.0), (x - sx * 0.2 + 1.6, 9.6, 50.0), bevel=0.2, flags=())
        k.box(p, 'dgrey', (min(x, sx * XF), 4.6, 40.0), (max(x, sx * XF), 7.4, 52.0), bevel=0.3, flags=())
    # schraege Front des Heckaufbaus (Glacis zum Truppenraum)
    k.prism(p, 'dgrey', [(-ZH, TOP + 4.0), (-(ZH - 4.0), TOP - 1.0), (-ZH, TOP - 1.0)], -XW + 0.5, XW - 0.5, flags=('rivets',))
    # Schlepppoller / Klampen an Deck des Hecks
    for x in (-16.0, 16.0):
        k.cyl(p, 'steel', (x, TOP + 4.0, 41.5), 0.9, 1.6, sides=8)


def build():
    p = k.RRPart('modlandingcraft', 5.0)
    hull(p)
    ramp(p)
    stern(p)
    return p


def main():
    part = build()
    k.build_and_write(part, ROOT, 'page-2987', os.path.join('data', 'base', 'components', 'bodies', 'modlandingcraft.pie'),
                      atlas=1024, maxd=30.0, tc=True, ground=-6.0, stride=2)


if __name__ == '__main__':
    main()
