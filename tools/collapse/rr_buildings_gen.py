#!/usr/bin/env python3
# Rock-Raiders-Gebaeude fuer die Tiefenbasis (Collapse Protocol, Wunsch 07.12. 17:47, Bilder w/ref/0712_1747/02, 04, 05, 08, 10, 13, 15, 16):
# im Untergrund zeigen die Gebaeude diesen Stil (src/modrrstyle.cpp ersetzt nur die Anzeige). Farben grau / tuerkis / gelb, Warnstreifen
# an jedem Modell, leuchtend gruene Teile, quadratische zweilagige Anlage mit Kraenen und Foerderbaendern (Layout der Power-Miners-Basis,
# deren Farben NICHT). Eigene Nachbauten ohne Noppen und ohne Marke.
# Ausgabe: data/base/structs/modrr_*.pie, data/base/modtex/page-29xx-modrr*{,_nm,_spec,_glow}.png, page-29xx_tcmask.png
# Aufruf: rr_buildings_gen.py [Wurzel] [Modellname ...]
import math, os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as ep   # noqa: E402
import rr_kit as k          # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]


# ---------------------------------------------------------------------------------------------------------------------------------
# Hauptquartier = Geraetehaus (Bild 05): tuerkiser Bau mit offener Halle, Leitern, graue Schraegdaecher, Deck mit Pult und Rundumleuchte,
# tuerkise Eckpodeste mit Lautsprechern, Warnstreifen an der Einfahrt. 2 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def hq():
    S = 12.0
    p = k.RRPart('modrr_hq', S)
    # Bodenplatte + Rand
    k.box(p, 'baseplate', (-116, 0, -116), (116, 6, 116), bevel=2.0, flags=())
    for sx in (-1, 1):
        for sz in (-1, 1):
            x0, z0 = sx * 116, sz * 116
            k.box(p, 'teal', (x0, 6, z0), (x0 - sx * 40, 16, z0 - sz * 40), flags=('brick',))
            k.speaker(p, (x0 - sx * 20, 16, z0 - sz * 20), 13.0)
    # Halle: Seitenwaende, Rueckwand, Sturz (Einfahrt vorn = -z)
    k.box(p, 'teal', (-72, 6, -58), (-30, 112, 74))
    k.box(p, 'teal', (30, 6, -58), (72, 112, 74))
    k.box(p, 'teal', (-30, 6, 50), (30, 112, 74))
    k.box(p, 'teal', (-30, 84, -58), (30, 112, 50))
    # innen: dunkle Rueckwand mit Pult, Boden mit Warnstreifen an der Einfahrt
    k.box(p, 'dgrey', (-29, 6, 44), (29, 84, 50), flags=())
    k.hexa(p, 'panel', [(-22, 6, 32), (22, 6, 32), (22, 6, 44), (-22, 6, 44), (-22, 34, 38), (22, 34, 38), (22, 34, 44), (-22, 34, 44)], flags=())
    k.box(p, 'hazard', (-40, 6, -76), (40, 8.5, -60), bevel=0.5, flags=())
    k.box(p, 'hazard', (-74, 16, 88), (74, 18.5, 98), bevel=0.5, flags=())
    # Sockelleisten dunkelgrau, gelbes Band unter dem Dach
    k.box(p, 'dgrey', (-76, 6, -62), (-28, 18, 78))
    k.box(p, 'dgrey', (28, 6, -62), (76, 18, 78))
    k.box(p, 'yellow', (-76, 110, -62), (76, 118, 78))
    # Daecher: graue Schraegen links/rechts, Mitte dunkles Deck
    for sx in (-1, 1):
        xo, xi = sx * 80, sx * 30
        y0, yo, yi = 118, 126, 152
        B = [(xo, y0, -66), (xi, y0, -66), (xi, y0, 82), (xo, y0, 82)]
        Tq = [(xo, yo, -66), (xi, yi, -66), (xi, yi, 82), (xo, yo, 82)]
        if sx > 0:
            B = [B[1], B[0], B[3], B[2]]; Tq = [Tq[1], Tq[0], Tq[3], Tq[2]]
        k.hexa(p, 'lgrey', B + Tq)
        # Warnstreifen quer ueber die linke Schraege (wie im Bild)
        if sx < 0:
            off = 0.6
            Bs = [(xo, yo + off - 0.01, -6), (xi, yi + off - 0.01, -6), (xi, yi + off - 0.01, 14), (xo, yo + off - 0.01, 14)]
            Ts = [(xo, yo + off + 1.2, -6), (xi, yi + off + 1.2, -6), (xi, yi + off + 1.2, 14), (xo, yo + off + 1.2, 14)]
            k.hexa(p, 'hazard', Bs + Ts, flags=())
            Bs = [(xo, yo + off - 0.01, 20), (xi, yi + off - 0.01, 20), (xi, yi + off - 0.01, 28), (xo, yo + off - 0.01, 28)]
            Ts = [(xo, yo + off + 1.2, 20), (xi, yi + off + 1.2, 20), (xi, yi + off + 1.2, 28), (xo, yo + off + 1.2, 28)]
            k.hexa(p, 'black', Bs + Ts, flags=())
    k.box(p, 'dgrey', (-30, 118, -66), (30, 152, 82))
    # Deck: Pult, Warnstreifen vorn, Rundumleuchte, Antenne, Kiste
    k.box(p, 'hazard', (-30, 152, -66), (30, 154.5, -50), bevel=0.4, flags=())
    k.hexa(p, 'panel', [(-20, 152, -30), (12, 152, -30), (12, 152, -14), (-20, 152, -14), (-20, 162, -24), (12, 162, -24), (12, 166, -14), (-20, 166, -14)], flags=())
    k.box(p, 'lgrey', (14, 152, 20), (28, 166, 46))
    k.box(p, 'black', (-28, 152, 40), (-6, 160, 78))
    k.light(p, (-22, 160, 58), 4.0, 'lamp_orange', h=7)
    k.cyl(p, 'dgrey', (22, 152, 66), 2.0, 4.0, sides=8)
    k.bar(p, 'lgrey', (22, 156, 66), (22, 196, 66), 0.9, 6)
    k.light(p, (22, 196, 66), 1.6, 'lamp_red', h=2.5)
    # Leitern links und rechts der Einfahrt (angelehnt), oben eine orange Lampe (Bild: Signal auf der Leiter)
    for sx in (-1, 1):
        k.ladder2(p, 'lgrey', (sx * 46, 6, -92), (sx * 46, 118, -64), 20.0, side=(1, 0, 0))
    k.light(p, (-46, 118, -62), 4.5, 'lamp_orange', h=8)
    # Spielerfarbe: Schild ueber der Einfahrt
    k.box(p, 'teamc', (-18, 92, -60.5), (18, 106, -57.5), bevel=0.6, flags=())
    return p


def base_plate(p, half_x, half_z, h=6.0):
    k.box(p, 'baseplate', (-half_x, 0, -half_z), (half_x, h, half_z), bevel=2.0, flags=())


def corner_lights(p, hx, hz, y, inset, kind='glass', r=3.2):
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.light(p, (sx * (hx - inset), y, sz * (hz - inset)), r, kind)


# ---------------------------------------------------------------------------------------------------------------------------------
# Kraftwerk (Bild 08 links): leuchtender gruener Kristallwuerfel auf dunklem Sockel, Gelaender ringsum, Warnschilder mit Pfeilen,
# Dach mit Warnstreifen-Pyramide und gruenen Lampen. 2 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def power():
    S = 12.0
    p = k.RRPart('modrr_power', S)
    base_plate(p, 116, 116)
    k.box(p, 'dgrey', (-92, 6, -92), (92, 20, 92))
    k.box(p, 'lgrey', (-70, 20, -70), (70, 28, 70))
    # Kristallwuerfel aus 2 x 2 x 2 Bloecken
    q = 30.0
    for ix in (-1, 0):
        for iz in (-1, 0):
            for iy in (0, 1):
                k.box(p, 'crystal', (ix * q * 2 + 2, 28 + iy * q * 2 + 1, iz * q * 2 + 2), ((ix + 1) * q * 2 - 2, 28 + (iy + 1) * q * 2 - 1, (iz + 1) * q * 2 - 2),
                      bevel=3.0, flags=())
    # Eckpfosten + Dachrahmen
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.box(p, 'dgrey', (sx * 62, 28, sz * 62), (sx * 72, 150, sz * 72))
    k.box(p, 'dgrey', (-74, 148, -74), (74, 158, 74))
    k.hexa(p, 'hazard', [(-66, 158, -66), (66, 158, -66), (66, 158, 66), (-66, 158, 66), (-22, 178, -22), (22, 178, -22), (22, 178, 22), (-22, 178, 22)], flags=())
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.light(p, (sx * 12, 178, sz * 12), 4.0, 'glass', h=9)
    # Warnschilder mit Pfeilen an zwei Seiten (aufrecht auf dem Dachrahmen)
    for sx in (-1, 1):
        k.box(p, 'arrows', (sx * 70, 158, -30), (sx * 76, 192, 30), bevel=0.8, flags=())
    # Gelaender auf dem Sockel, vorn mit Warnschildern
    hh = 86.0
    k.railing(p, 'dgrey', [(-hh, 20, -hh), (hh, 20, -hh), (hh, 20, hh), (-hh, 20, hh), (-hh, 20, -hh + 30)], 26.0, post_every=34.0, r=1.6)
    for x in (-50, 50):
        k.box(p, 'hazard', (x - 18, 30, -hh - 1.5), (x + 18, 44, -hh + 1.5), bevel=0.5, flags=())
    # Leitungen zu den Ecken + Lampen
    for sx in (-1, 1):
        k.poly_tube(p, 'black', [(sx * 72, 40, 40), (sx * 98, 40, 40), (sx * 104, 6, 60)], 2.6, 8)
    corner_lights(p, 116, 116, 6, 12, 'glass', 4.0)
    # Pult vorn rechts
    k.hexa(p, 'panel', [(54, 6, -112), (90, 6, -112), (90, 6, -98), (54, 6, -98), (54, 24, -106), (90, 24, -106), (90, 30, -98), (54, 30, -98)], flags=())
    k.box(p, 'teamc', (-30, 150, -75.5), (30, 156, -73.5), bevel=0.4, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Forschung = Ausbau-Turm (Bild 08 rechts): Sockel mit Warnstreifen, tuerkise Schraegbeine, schwarzes Mittelteil, graue Plattform mit
# gelben Pfeilschildern, tuerkise Wanne, schwarzer Rahmen oben mit Scanner und gruenen Lampen, Schuette an der Seite. 2 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def research():
    S = 12.0
    p = k.RRPart('modrr_research', S)
    base_plate(p, 116, 116)
    k.box(p, 'lgrey', (-66, 6, -66), (66, 40, 66))
    k.box(p, 'dgrey', (-60, 40, -60), (60, 52, 60))
    k.box(p, 'yellow', (-62, 52, -62), (62, 58, 62))
    k.hexa(p, 'hazard', [(-30, 6, -68), (30, 6, -68), (30, 6, -66), (-30, 6, -66), (-30, 34, -68), (30, 34, -68), (30, 34, -66), (-30, 34, -66)], flags=())
    # tuerkise Schraegbeine (Pyramidenstumpf in vier Teilen) + schwarzer Kern
    k.box(p, 'black', (-34, 58, -34), (34, 150, 34))
    for a in range(4):
        R = ep.M_ry(a * math.pi / 2)
        P8 = [(-46, 58, -62), (46, 58, -62), (34, 58, -40), (-34, 58, -40), (-34, 140, -40), (34, 140, -40), (30, 140, -34), (-30, 140, -34)]
        P8 = [tuple(ep.tp(R, q)) for q in P8]
        # Reihenfolge fuer hexa: unten 4, oben 4
        k.hexa(p, 'teal', P8)
    k.box(p, 'yellow', (-44, 140, -44), (44, 146, 44))
    # Plattform mit Pfeilschildern
    k.box(p, 'lgrey', (-78, 146, -78), (78, 168, 78))
    for a in range(4):
        R = ep.M_ry(a * math.pi / 2)
        for x in (-52, 52):
            c0 = ep.tp(R, (x - 18, 150, -79.5)); c1 = ep.tp(R, (x + 18, 184, -77.0))
            k.box(p, 'arrows', c0, c1, bevel=0.6, flags=())
        k.box(p, 'hazard', ep.tp(R, (-30, 166, -79.5)), ep.tp(R, (30, 170, -77.5)), bevel=0.3, flags=())
    # Wanne (tuerkis) und oberer Rahmen
    k.box(p, 'teal', (-44, 168, -44), (44, 182, 44))
    k.box(p, 'black', (-36, 176, -36), (36, 184, 36))
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.box(p, 'lgrey', (sx * 50, 168, sz * 50), (sx * 62, 232, sz * 62))
    k.box(p, 'lgrey', (-64, 232, -64), (64, 244, 64))
    k.box(p, 'black', (-46, 244, -10), (46, 256, 10))
    for sx in (-1, 1):
        k.light(p, (sx * 56, 244, -56), 4.5, 'glass', h=10)
        k.light(p, (sx * 56, 244, 56), 4.5, 'glass', h=10)
    # Scanner oben: graue Arme, rote Linse
    k.cyl(p, 'dgrey', (0, 256, 0), 9.0, 6.0, sides=12)
    k.bar(p, 'lgrey', (-22, 266, 0), (22, 266, 0), 3.0, 8)
    k.cyl(p, 'lgrey', (0, 262, 0), 6.0, 10.0, sides=12)
    k.cyl(p, 'lamp_red', (0, 262, -6), 4.0, 2.0, axis='-z', sides=12)
    # Schuette an der rechten Seite (graue Wanne auf Stuetze)
    k.hexa(p, 'lgrey', [(66, 34, -30), (112, 30, -30), (112, 30, 20), (66, 34, 20), (66, 52, -34), (116, 46, -34), (116, 46, 24), (66, 52, 24)])
    k.box(p, 'dgrey', (96, 6, -12), (106, 30, 2))
    k.box(p, 'yellow', (66, 52, -36), (118, 55, 26))
    k.box(p, 'teamc', (-24, 150, -79.6), (24, 162, -77.6), bevel=0.4, flags=())
    corner_lights(p, 116, 116, 6, 12, 'glass', 4.0)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Fabrik = Fahrzeugbucht (Bilder 04, 10, 13): zweilagig, unten tuerkise Halle mit Tor im Warnstreifen-Rahmen und gruenen Leuchtsaeulen,
# oben Deck mit Gelaender, Steuerkabine mit gruenen Scheiben, gelber Kran mit Haken, Foerderband von vorn rechts aufs Deck. 3 x 3 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def factory():
    S = 14.0
    p = k.RRPart('modrr_factory', S)
    base_plate(p, 178, 178)
    k.box(p, 'dgrey', (-160, 6, -60), (160, 14, 164))
    # Halle
    k.box(p, 'teal', (-150, 14, -40), (-60, 100, 150))
    k.box(p, 'teal', (60, 14, -40), (150, 100, 150))
    k.box(p, 'teal', (-60, 14, 120), (60, 100, 150))
    k.box(p, 'teal', (-60, 82, -40), (60, 100, 120))
    k.box(p, 'dgrey', (-59, 14, 112), (59, 82, 120), flags=())
    # Tor-Rahmen mit Warnstreifen
    k.box(p, 'hazard', (-72, 14, -46), (-60, 86, -38), bevel=0.8, flags=())
    k.box(p, 'hazard', (60, 14, -46), (72, 86, -38), bevel=0.8, flags=())
    k.box(p, 'hazard', (-72, 82, -46), (72, 92, -38), bevel=0.8, flags=())
    k.box(p, 'hazard', (-66, 6, -100), (66, 8.5, -60), bevel=0.5, flags=())
    # gruene Leuchtsaeulen neben dem Tor
    for sx in (-1, 1):
        k.cyl(p, 'glass', (sx * 86, 14, -48), 7.0, 72.0, sides=12)
        k.cyl(p, 'dgrey', (sx * 86, 86, -48), 9.0, 6.0, sides=12)
        k.cyl(p, 'dgrey', (sx * 86, 8, -48), 9.0, 6.0, sides=12)
    # Seitenfenster (gruen) und Lueftungsgitter
    for sx in (-1, 1):
        k.box(p, 'glass', (sx * 150.5 - 1, 50, 10), (sx * 150.5 + 1, 74, 60), bevel=0.6, flags=())
        k.box(p, 'grille', (sx * 150.5 - 1, 30, 80), (sx * 150.5 + 1, 74, 130), bevel=0.4, flags=())
    # Deck
    k.box(p, 'lgrey', (-164, 100, -56), (164, 112, 166))
    k.box(p, 'yellow', (-166, 96, -58), (166, 100, 168))
    k.railing(p, 'dgrey', [(-160, 112, 40), (-160, 112, -52), (40, 112, -52)], 20.0, post_every=40.0, r=1.7)
    for x in (-120, -40):
        k.box(p, 'arrows2', (x - 22, 98, -58.5), (x + 22, 112, -56.5), bevel=0.4, flags=())
    # Steuerkabine
    k.box(p, 'teal', (-156, 112, 70), (-70, 160, 160))
    k.box(p, 'glass', (-150, 128, 68), (-76, 152, 72), bevel=0.8, flags=())
    k.box(p, 'glass', (-158, 128, 80), (-154, 152, 150), bevel=0.8, flags=())
    k.box(p, 'dgrey', (-160, 160, 66), (-66, 168, 164))
    k.light(p, (-150, 168, 72), 4.0, 'lamp_orange', h=8)
    k.box(p, 'teamc', (-140, 114, 67.5), (-86, 124, 70.5), bevel=0.4, flags=())
    k.cyl(p, 'dgrey', (-90, 168, 140), 3.0, 6.0, sides=8)
    k.bar(p, 'lgrey', (-90, 172, 140), (-90, 214, 140), 1.1, 6)
    k.light(p, (-90, 214, 140), 2.0, 'lamp_red', h=3)
    # Kran: gelber Turm, Ausleger, Gegengewicht, Seil mit Haken
    k.box(p, 'dgrey', (96, 112, 104), (132, 120, 140))
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.bar(p, 'yellow', (114 + sx * 12, 120, 122 + sz * 12), (114 + sx * 9, 250, 122 + sz * 9), 2.4, 8)
    y = 130
    while y < 245:
        for (a, b) in (((102, 0, 110), (126, 0, 110)), ((102, 0, 134), (126, 0, 134)), ((102, 0, 110), (102, 0, 134)), ((126, 0, 110), (126, 0, 134))):
            k.bar(p, 'yellow', (a[0], y, a[2]), (b[0], y + 12, b[2]), 1.2, 6)
        y += 24
    k.box(p, 'yellow', (100, 248, 108), (128, 262, 136))
    k.box(p, 'lgrey', (104, 252, 104), (124, 262, 112))   # Fuehrerhaus
    k.box(p, 'glass', (106, 254, 102.5), (122, 260, 104.5), bevel=0.4, flags=())
    k.box(p, 'yellow', (-60, 262, 116), (176, 272, 128))  # Ausleger
    k.box(p, 'dgrey', (138, 240, 108), (172, 262, 136))   # Gegengewicht
    k.box(p, 'hazard', (138, 252, 107), (172, 260, 108.5), bevel=0.3, flags=())
    k.bar(p, 'black', (-40, 262, 122), (-40, 190, 122), 0.8, 6)
    k.box(p, 'dgrey', (-48, 176, 114), (-32, 190, 130))
    k.poly_tube(p, 'steel', [(-40, 176, 122), (-40, 168, 122), (-46, 162, 122), (-40, 158, 122)], 1.6, 6, round_corners=False)
    # Foerderband von vorn rechts aufs Deck
    k.hexa(p, 'track', [(96, 18, -174), (130, 18, -174), (130, 104, -60), (96, 104, -60), (96, 22, -174), (130, 22, -174), (130, 108, -60), (96, 108, -60)], flags=())
    for zz, yy in ((-160, 18), (-120, 50), (-84, 80)):
        for sx in (96, 130):
            k.box(p, 'lgrey', (sx - 4, 6, zz - 4), (sx + 4, yy, zz + 4))
    k.box(p, 'yellow', (92, 14, -176), (134, 20, -170))
    for sx in (92, 134):
        k.hexa(p, 'yellow', [(sx - 2, 22, -174), (sx + 2, 22, -174), (sx + 2, 108, -60), (sx - 2, 108, -60), (sx - 2, 28, -174), (sx + 2, 28, -174), (sx + 2, 114, -60), (sx - 2, 114, -60)])
    for i, (zz, yy) in enumerate(((-150, 34), (-118, 58), (-90, 80))):
        k.crystal(p, 'brown', (113 + (i - 1) * 6, yy, zz), 6.0, 10.0, tilt=0.4, yaw=i)
    corner_lights(p, 178, 178, 6, 14, 'glass', 4.5)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Cyborg-Fabrik = Teleport-Plattform (Bilder 02, 10): graue Platte, tuerkiser Bogen mit Lampen, gruen leuchtende Scheibe. 1 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def teleport():
    S = 10.0
    p = k.RRPart('modrr_teleport', S)
    base_plate(p, 58, 116)
    k.box(p, 'dgrey', (-50, 6, -100), (50, 14, 100))
    k.cyl(p, 'lgrey', (0, 14, -10), 42.0, 6.0, sides=24)
    k.cyl(p, 'glass', (0, 20, -10), 34.0, 2.0, sides=24)
    k.box(p, 'hazard', (-50, 14, -104), (50, 16.5, -90), bevel=0.4, flags=())
    for sx in (-1, 1):
        k.box(p, 'teal', (sx * 40, 14, -46), (sx * 54, 120, -30))
        k.box(p, 'teal', (sx * 40, 14, 10), (sx * 54, 120, 26))
        k.box(p, 'dgrey', (sx * 38, 100, -50), (sx * 56, 108, 30))
        for zz in (-38, 18):
            k.light(p, (sx * 47, 120, zz), 3.2, 'glass', h=7)
    k.box(p, 'teal', (-56, 120, -50), (56, 132, 30))
    k.box(p, 'arrows', (-20, 104, -51.5), (20, 132, -49.5), bevel=0.4, flags=())
    k.box(p, 'teamc', (-30, 122, 30), (30, 130, 32), bevel=0.3, flags=())
    # Pult hinten
    k.hexa(p, 'panel', [(-24, 14, 60), (24, 14, 60), (24, 14, 80), (-24, 14, 80), (-24, 34, 70), (24, 34, 70), (24, 40, 80), (-24, 40, 80)], flags=())
    k.box(p, 'lgrey', (-30, 14, 80), (30, 50, 96))
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# VTOL-Fabrik = Landeplattform (Bild 11: rote Plattform mit Warnstreifen) mit Turm und Lampen. 3 x 3 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def landing():
    S = 14.0
    p = k.RRPart('modrr_landing', S)
    base_plate(p, 178, 178)
    k.box(p, 'dgrey', (-150, 6, -150), (150, 34, 150))
    k.box(p, 'redplate', (-142, 34, -142), (142, 40, 142), flags=())
    for a in range(4):
        R = ep.M_ry(a * math.pi / 2)
        k.box(p, 'hazard', ep.tp(R, (-142, 34, -152)), ep.tp(R, (142, 41, -142)), bevel=0.6, flags=())
    # Landekreuz (gelb)
    k.box(p, 'yellow', (-70, 40, -10), (70, 41.5, 10), bevel=0.3, flags=())
    k.box(p, 'yellow', (-10, 40, -70), (10, 41.5, 70), bevel=0.3, flags=())
    for a in range(8):
        ang = a * math.pi / 4
        k.light(p, (math.cos(ang) * 120, 40, math.sin(ang) * 120), 3.5, 'lamp_orange' if a % 2 else 'glass', h=6)
    # Rampe vorn
    k.hexa(p, 'lgrey', [(-40, 6, -176), (40, 6, -176), (40, 6, -150), (-40, 6, -150), (-40, 6, -176), (40, 6, -176), (40, 34, -150), (-40, 34, -150)])
    # Lotsenturm hinten rechts
    k.box(p, 'teal', (110, 40, 110), (150, 120, 150))
    k.box(p, 'glass', (108, 96, 112), (152, 112, 148), bevel=0.6, flags=())
    k.box(p, 'dgrey', (106, 120, 106), (154, 128, 154))
    k.dish(p, 'lgrey', (130, 128, 130), 16.0, 6.0, inner_mat='white')
    k.light(p, (114, 128, 114), 3.0, 'lamp_red', h=5)
    k.box(p, 'teamc', (112, 70, 107.5), (148, 82, 110), bevel=0.3, flags=())
    corner_lights(p, 178, 178, 6, 14, 'glass', 4.5)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Befehlsrelais = Funkstation mit dem seltenen Bauteil (Wunsch 07.12. 18:10): graue Satellitenschuessel, die in eine leuchtend gruene,
# flache Schuessel uebergeht (eine Art Laser), auf tuerkisem Mast mit Geraeteraum. 2 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def relay():
    S = 12.0
    p = k.RRPart('modrr_relay', S)
    base_plate(p, 116, 116)
    k.box(p, 'teal', (-70, 6, -20), (10, 70, 70))
    k.box(p, 'yellow', (-72, 70, -22), (12, 76, 72))
    k.box(p, 'dgrey', (-72, 76, -22), (12, 84, 72))
    k.box(p, 'glass', (-60, 36, -21.5), (-10, 56, -19.5), bevel=0.5, flags=())
    k.box(p, 'grille', (-71.5, 20, 0), (-69.5, 56, 50), bevel=0.4, flags=())
    k.hexa(p, 'hazard', [(-74, 6, -24), (14, 6, -24), (14, 6, -20), (-74, 6, -20), (-74, 14, -24), (14, 14, -24), (14, 14, -20), (-74, 14, -20)], flags=())
    # Mast
    k.box(p, 'dgrey', (30, 6, -30), (90, 18, 30))
    k.cyl(p, 'teal', (60, 18, 0), 14.0, 120.0, sides=16)
    k.box(p, 'yellow', (44, 60, -16), (76, 66, 16))
    k.cyl(p, 'dgrey', (60, 138, 0), 18.0, 10.0, sides=16)
    rare_dish(p, (60, 148, 0), 1.0)
    k.box(p, 'teamc', (-50, 60, -22.5), (-10, 68, -20.5), bevel=0.3, flags=())
    k.ladder2(p, 'lgrey', (60, 18, -22), (60, 136, -17), 12.0, side=(1, 0, 0))
    corner_lights(p, 116, 116, 6, 12, 'glass', 4.0)
    return p


def rare_dish(p, c, s):
    """seltenes Bauteil: graue Schuessel geht in eine leuchtend gruene flache Schuessel ueber, mittig ein Laser-Emitter"""
    S = p.S
    x, y, z = c
    M = ep.mul(ep.M_t(x, y, z), ep.M_rx(-0.55))
    k.cyl(p, 'dgrey', (0, 0, 0), 5 * s, 10 * s, M=M, sides=12)
    # aeussere graue Schuessel
    prof = [(10 * s + 22 * s * (q / 6.0) ** 2, 46 * s * q / 6.0) for q in range(6, 2, -1)]   # Innenseite (nach innen laufend: Normalen nach oben)
    k.lathe(p, 'lgrey', prof, (0, 0, 0), M=M, sides=24)
    # innen: flache gruene Leuchtscheibe (uebergehend)
    # Unterseite (Profil nach innen: Normalen nach aussen/unten), Rand, Innenseite grau, innen flache gruene Leuchtscheibe
    t = 0.8 * s
    prof_u = [(10 * s + 22 * s * (q / 6.0) ** 2 - t, 46 * s * q / 6.0) for q in range(6, -1, -1)]
    k.lathe(p, 'dgrey', prof_u[::-1], (0, 0, 0), M=M, sides=24)
    k.lathe(p, 'lgrey', [(10 * s + 22 * s - t, 46 * s), (10 * s + 22 * s, 46 * s)], (0, 0, 0), M=M, sides=24)
    k.lathe(p, 'glass', [(10 * s + 22 * s * (2.6 / 6.0) ** 2 + 0.3 * s, 46 * s * 2.6 / 6.0), (10.6 * s, 0.0)], (0, 0, 0), M=M, sides=24)
    # Emitter: Stab mit roter Spitze, drei Streben
    k.cyl(p, 'dgrey', (0, 10 * s, 0), 3 * s, 26 * s, M=M, sides=10)
    k.cyl(p, 'lamp_red', (0, 36 * s, 0), 2.4 * s, 3 * s, M=M, sides=10)
    for a in range(3):
        ang = a * 2 * math.pi / 3
        A = ep.tp(M, (math.cos(ang) * 40 * s, 10 * s + 22 * s * (40 / 46.0) ** 2, math.sin(ang) * 40 * s))
        B = ep.tp(M, (0, 30 * s, 0))
        k.bar(p, 'dgrey', A, B, 0.9 * s, 6)


# ---------------------------------------------------------------------------------------------------------------------------------
# Reparatur (Bild 10: kleiner Kran/Werkstatt): graue Plattform, gelber Schwenkarm mit Werkzeugkopf, Werkzeugkiste. 1 x 1 Feld.
# ---------------------------------------------------------------------------------------------------------------------------------
def repair():
    S = 8.0
    p = k.RRPart('modrr_repair', S)
    base_plate(p, 58, 58)
    k.box(p, 'dgrey', (-50, 6, -50), (50, 12, 50))
    k.box(p, 'hazard', (-50, 12, -50), (50, 14, -40), bevel=0.3, flags=())
    k.box(p, 'teal', (26, 12, 26), (48, 70, 48))
    k.cyl(p, 'yellow', (37, 70, 37), 7.0, 8.0, sides=12)
    k.box(p, 'yellow', (-14, 78, 31), (44, 86, 43))
    k.bar(p, 'black', (-8, 78, 37), (-8, 50, 37), 0.6, 6)
    k.box(p, 'dgrey', (-14, 40, 31), (-2, 50, 43))
    k.cyl(p, 'steel', (-8, 32, 37), 2.0, 8.0, sides=8)
    k.box(p, 'red', (-46, 12, 20), (-22, 30, 46))
    k.box(p, 'lgrey', (-44, 30, 22), (-24, 34, 44))
    k.light(p, (37, 86 - 8, 26 - 1), 2.5, 'lamp_orange', h=4)
    k.box(p, 'teamc', (26, 50, 25), (48, 58, 26.5), bevel=0.3, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Wiederauffuellplatz: kleine rote Landeplatte mit Warnstreifen und Lampen. 1 x 1 Feld.
# ---------------------------------------------------------------------------------------------------------------------------------
def rearm():
    S = 8.0
    p = k.RRPart('modrr_rearm', S)
    base_plate(p, 58, 58)
    k.box(p, 'dgrey', (-52, 6, -52), (52, 14, 52))
    k.box(p, 'redplate', (-46, 14, -46), (46, 17, 46), flags=())
    for a in range(4):
        R = ep.M_ry(a * math.pi / 2)
        k.box(p, 'hazard', ep.tp(R, (-46, 14, -52)), ep.tp(R, (46, 17.5, -46)), bevel=0.3, flags=())
    k.box(p, 'yellow', (-26, 17, -4), (26, 18, 4), bevel=0.2, flags=())
    k.box(p, 'yellow', (-4, 17, -26), (4, 18, 26), bevel=0.2, flags=())
    corner_lights(p, 52, 52, 14, 6, 'lamp_orange', 2.6)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Turm (Verteidigung, Bild 15): braunes Holzgitter-Geruest, oben Plattform mit Gelaender, die Waffe sitzt am Anschluss. 1 x 1 Feld.
# ---------------------------------------------------------------------------------------------------------------------------------
def tower():
    S = 8.0
    p = k.RRPart('modrr_tower', S)
    base_plate(p, 56, 56)
    k.box(p, 'dgrey', (-48, 6, -48), (48, 12, 48))
    top = 104.0   # Waffe auf 114 wie bei den WZ-Wachtuermen (113-122): die Geschosse starten an derselben Stelle
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.bar(p, 'wood', (sx * 40, 12, sz * 40), (sx * 22, top, sz * 22), 3.0, 8)
            k.box(p, 'dgrey', (sx * 40 - 7, 12, sz * 40 - 7), (sx * 40 + 7, 18, sz * 40 + 7))
    # Querstreben (X) auf jeder Seite, zwei Felder
    def L(t, sx, sz):
        return (sx * (40 - 18 * t), 12 + (top - 12) * t, sz * (40 - 18 * t))
    for a in range(4):
        corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
        (ax, az), (bx, bz) = corners[a], corners[(a + 1) % 4]
        for t0, t1 in ((0.0, 0.5), (0.5, 1.0)):
            k.bar(p, 'wood', L(t0, ax, az), L(t1, bx, bz), 1.8, 6)
            k.bar(p, 'wood', L(t0, bx, bz), L(t1, ax, az), 1.8, 6)
        k.bar(p, 'wood', L(0.5, ax, az), L(0.5, bx, bz), 2.0, 6)
    k.box(p, 'dgrey', (-32, top, -32), (32, top + 8, 32))
    k.box(p, 'yellow', (-33, top + 8, -33), (33, top + 10, 33))
    k.railing(p, 'dgrey', [(-30, top + 10, -30), (30, top + 10, -30), (30, top + 10, 30), (-30, top + 10, 30), (-30, top + 10, -30)], 10.0, post_every=30.0, r=1.0)
    k.box(p, 'hazard', (-30, top + 2, -33.5), (30, top + 7, -32), bevel=0.3, flags=())
    k.light(p, (26, top + 10, 26), 2.2, 'lamp_orange', h=4)
    k.box(p, 'teamc', (-14, top + 1, 32), (14, top + 7, 33.5), bevel=0.3, flags=())
    k.connector(p, 0, top + 10, 0)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Foerderturm = Kristall-Ladestation (Bild 15 links): Generator mit Warnstreifen-Front, drei gruene Kristalle oben, Rohr mit Ausleger.
# 1 x 1 Feld.
# ---------------------------------------------------------------------------------------------------------------------------------
def charger():
    S = 8.0
    p = k.RRPart('modrr_charger', S)
    base_plate(p, 58, 58)
    k.box(p, 'dgrey', (-50, 6, -50), (50, 12, 50))
    k.box(p, 'teal', (-34, 12, -30), (34, 56, 30))
    k.box(p, 'hazard', (-34, 14, -31.5), (34, 50, -30), bevel=0.4, flags=())
    k.box(p, 'dgrey', (-36, 56, -32), (36, 62, 32))
    for i, x in enumerate((-20, 0, 20)):
        k.cyl(p, 'dgrey', (x, 62, 0), 7.0, 4.0, sides=10)
        k.crystal(p, 'crystal', (x, 66, 0), 6.0, 22.0, tilt=0.0, yaw=i * 0.7)
    # Rohr mit Ausleger (schwarz/grau)
    k.box(p, 'black', (-48, 12, 32), (-38, 70, 42))
    k.poly_tube(p, 'lgrey', [(-43, 70, 37), (-43, 84, 37), (-43, 84, 6), (-43, 76, -10)], 3.0, 10)
    k.cyl(p, 'dgrey', (-43, 68, -14), 5.0, 8.0, sides=10)
    k.light(p, (40, 12, -40), 2.6, 'glass', h=5)
    k.box(p, 'teamc', (10, 40, 30), (30, 50, 31.5), bevel=0.3, flags=())
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Wohncontainer (Bild 15 rechts): grau mit braunem Rahmen, gelben Kanten, gruener Tuer, Schuessel auf dem Dach, auf gelben Stuetzen,
# Treppen an den Seiten. 2 x 2 Felder (fuer Unterkuenfte/Kasernen).
# ---------------------------------------------------------------------------------------------------------------------------------
def habitat():
    S = 12.0
    p = k.RRPart('modrr_habitat', S)
    base_plate(p, 116, 116)
    # achteckige Grundplatte (dunkel)
    k.box(p, 'dgrey', (-104, 6, -80), (104, 12, 80))
    for sx in (-1, 1):
        for sz in (-1, 1):
            k.cyl(p, 'yellow', (sx * 80, 12, sz * 52), 6.0, 26.0, sides=12)
    k.box(p, 'lgrey', (-96, 38, -60), (96, 118, 60))
    k.box(p, 'yellow', (-100, 34, -64), (100, 40, 64))
    k.box(p, 'yellow', (-100, 116, -64), (100, 122, 64))
    # brauner Rahmen
    for x in (-98, -50, 50, 98):
        k.box(p, 'brown', (x - 4, 40, -63), (x + 4, 122, -59))
        k.box(p, 'brown', (x - 4, 40, 59), (x + 4, 122, 63))
    k.box(p, 'brown', (-98, 118, -63), (98, 126, -55))
    # gruene Tuer (Doppeltuer) und Fenster mit braunen Gittern
    k.box(p, 'green', (-26, 40, -62), (26, 108, -59.5), bevel=0.6, flags=())
    k.box(p, 'dgrey', (-1, 40, -62.5), (1, 108, -61.5), bevel=0.1, flags=())
    for sx in (-1, 1):
        k.cyl(p, 'lgrey', (sx * 8, 78, -62), 2.0, 3.0, axis='-z', sides=8)
        k.box(p, 'glass', (sx * 74 - 14, 74, -61), (sx * 74 + 14, 100, -59.5), bevel=0.4, flags=())
        for q in (-6, 0, 6):
            k.box(p, 'brown', (sx * 74 + q - 0.8, 74, -62), (sx * 74 + q + 0.8, 100, -61), bevel=0.2, flags=())
    # gelbes Gelaender vor der Tuer + Stufen
    k.poly_tube(p, 'yellow', [(-34, 40, -74), (-34, 54, -74), (34, 54, -74), (34, 40, -74)], 1.6, 8)
    for i in range(3):
        k.box(p, 'lgrey', (-30, 12 + i * 9, -96 + i * 10), (30, 21 + i * 9, -64))
    # Schuessel auf dem Dach + Schild
    k.box(p, 'dgrey', (-100, 126, -64), (100, 132, 64))
    k.cyl(p, 'dgrey', (0, 132, 10), 4.0, 14.0, sides=10)
    k.dish(p, 'lgrey', (0, 146, 10), 26.0, 8.0, inner_mat='glass')
    k.box(p, 'white', (96, 80, -20), (98, 108, 20), bevel=0.3, flags=())
    k.box(p, 'teamc', (-40, 110, -64.5), (40, 116, -62), bevel=0.3, flags=())
    corner_lights(p, 116, 116, 6, 12, 'glass', 4.0)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Minenlampe (Nutzer 10.12. 22:26 "Minen-Lampenpfosten, um die Tunnel und Basen auszuleuchten. Sie sollen eher klein sein und zum Rock
# Raiders Thema passen"): kleiner Pfosten auf gelb-schwarzem Fuss, oben ein gelber Kaefig mit warmweisser Lampe und kurzem Ausleger,
# 1 x 1 Feld (die Engine gibt ihr ein warmes Punktlicht und einen Lichtschein).
# ---------------------------------------------------------------------------------------------------------------------------------
def minelamp():
    S = 5.0
    p = k.RRPart('modrr_minelamp', S)
    k.box(p, 'dgrey', (-13, 0, -13), (13, 5, 13), bevel=1.2, flags=())
    k.box(p, 'hazard', (-11, 5, -11), (11, 9, 11), bevel=0.5, flags=())
    k.box(p, 'black', (-6, 9, -6), (6, 13, 6), bevel=0.6, flags=())
    # Pfosten (grau), auf halber Hoehe gelbe Schelle
    k.cyl(p, 'lgrey', (0, 13, 0), 2.6, 52.0, sides=12)
    k.cyl(p, 'yellow', (0, 38, 0), 3.4, 4.0, sides=12)
    # Kopf: gelbes Gehaeuse, Kaefig aus schwarzen Staeben, Lampe warmweiss (leuchtet)
    k.box(p, 'yellow', (-6, 64, -6), (6, 68, 6), bevel=0.8, flags=())
    k.cyl(p, 'lamp_white', (0, 68, 0), 4.2, 9.0, sides=14, r2=3.4)
    for a in range(4):
        ang = a * math.pi / 2 + math.pi / 4
        x, z = math.cos(ang) * 5.2, math.sin(ang) * 5.2
        k.bar(p, 'black', (x, 67, z), (x, 78, z), 0.7, 6)
    k.box(p, 'yellow', (-6, 78, -6), (6, 81, 6), bevel=0.8, flags=())
    # kurzer Ausleger mit roter Warnleuchte
    k.bar(p, 'dgrey', (0, 56, 0), (0, 56, -10), 1.2, 8)
    k.light(p, (0, 54, -11.5), 1.6, 'lamp_red', h=2.4)
    return p


# ---------------------------------------------------------------------------------------------------------------------------------
# Kristall-Schildgenerator (Nutzer 10.12. 22:26 "Supreme Commander Kuppelschild: eine leuchtend gruene Variante hinzufuegen (ist powered
# durch die gruenen Kristalle)"): dunkler achteckiger Sockel mit Warnstreifen, vier gruene Kristallsaeulen im Ring, in der Mitte ein hoher
# Kristall in einem tuerkisen Fuehrungsring (Kuppel-Sender), Kabelkaesten. 2 x 2 Felder.
# ---------------------------------------------------------------------------------------------------------------------------------
def shieldcrystal():
    S = 10.0
    p = k.RRPart('modrr_shieldcrystal', S)
    base_plate(p, 112, 112)
    k.box(p, 'dgrey', (-92, 6, -92), (92, 14, 92), bevel=2.0)
    k.box(p, 'hazard', (-88, 14, -88), (88, 18, 88), bevel=0.6, flags=())
    k.box(p, 'black', (-60, 18, -60), (60, 30, 60), bevel=1.5)
    for i in range(4):
        a = i * math.pi / 2 + math.pi / 4
        x, z = math.cos(a) * 62, math.sin(a) * 62
        k.cyl(p, 'dgrey', (x, 18, z), 12.0, 8.0, sides=10)
        k.crystal(p, 'crystal', (x, 26, z), 9.0, 48.0, tilt=0.12, yaw=a)
        k.box(p, 'teal', (x * 0.55 - 6, 30, z * 0.55 - 6), (x * 0.55 + 6, 42, z * 0.55 + 6), bevel=1.0)
    # Mitte: hoher Kristall in einem Fuehrungsring
    k.cyl(p, 'lgrey', (0, 30, 0), 22.0, 10.0, sides=16)
    k.crystal(p, 'crystal', (0, 40, 0), 13.0, 92.0, tilt=0.0, yaw=0.3)
    k.cyl(p, 'teal', (0, 82, 0), 26.0, 6.0, sides=20, r2=26.0)
    k.cyl(p, 'black', (0, 82, 0), 20.0, 6.2, sides=20)
    for i in range(3):
        a = i * 2 * math.pi / 3
        k.bar(p, 'lgrey', (math.cos(a) * 22, 30, math.sin(a) * 22), (math.cos(a) * 23, 82, math.sin(a) * 23), 2.0, 8)
    corner_lights(p, 92, 92, 18, 8, 'glass', 3.0)
    return p


BUILDINGS = {
    'hq': (hq, 'page-2930-modrrhq', 'data/base/structs/modrr_hq.pie', 1024),
    'power': (power, 'page-2931-modrrpower', 'data/base/structs/modrr_power.pie', 1024),
    'research': (research, 'page-2932-modrrresearch', 'data/base/structs/modrr_research.pie', 1024),
    'factory': (factory, 'page-2933-modrrfactory', 'data/base/structs/modrr_factory.pie', 1024),
    'teleport': (teleport, 'page-2934-modrrteleport', 'data/base/structs/modrr_teleport.pie', 512),
    'landing': (landing, 'page-2935-modrrlanding', 'data/base/structs/modrr_landing.pie', 1024),
    'relay': (relay, 'page-2936-modrrrelay', 'data/base/structs/modrr_relay.pie', 1024),
    'repair': (repair, 'page-2937-modrrrepair', 'data/base/structs/modrr_repair.pie', 512),
    'rearm': (rearm, 'page-2938-modrrrearm', 'data/base/structs/modrr_rearm.pie', 512),
    'tower': (tower, 'page-2939-modrrtower', 'data/base/structs/modrr_tower.pie', 512),
    'charger': (charger, 'page-2940-modrrcharger', 'data/base/structs/modrr_charger.pie', 512),
    'habitat': (habitat, 'page-2941-modrrhabitat', 'data/base/structs/modrr_habitat.pie', 1024),
    'minelamp': (minelamp, 'page-2943-modrrminelamp', 'data/base/structs/modrr_minelamp.pie', 256),
    'shieldcrystal': (shieldcrystal, 'page-2944-modrrshieldcrystal', 'data/base/structs/modrr_shieldcrystal.pie', 1024),
}


def main():
    for name, (fn, page, out, atlas) in BUILDINGS.items():
        if ONLY and name not in ONLY:
            continue
        part = fn()
        k.build_and_write(part, ROOT, page, out, atlas=atlas)


if __name__ == '__main__':
    main()


def glow_pool():
    """Lichtlache am Boden (Rock-Raiders-Hoehlen: farbige Lichtpfuetzen unter den Gebaeuden): flaches Quadrat, weisser weicher Verlauf -
    die Engine toent es je Gebaeude (gruen, orange) und blendet es additiv ein (src/modrrstyle.cpp drawGlows)"""
    from PIL import Image
    S = 128
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    r = np.hypot((xx + 0.5 - S / 2) / (S / 2), (yy + 0.5 - S / 2) / (S / 2))
    v = np.clip(1 - r, 0, 1) ** 2.2 * 255
    Image.fromarray(np.repeat(v.astype(np.uint8)[..., None], 3, -1)).save(os.path.join(ROOT, 'data', 'base', 'modtex', 'page-2942-modrrglow.png'))
    R = 64.0
    pts = [(-R, 0.0, -R), (R, 0.0, -R), (R, 0.0, R), (-R, 0.0, R)]
    uv = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    o = ['PIE 3', 'TYPE 202', 'TEXTURE 0 page-2942-modrrglow.png 0 0', 'LEVELS 1', 'LEVEL 1', 'POINTS 4'] + ['\t%.3f %.3f %.3f' % q for q in pts] + ['POLYGONS 2']
    for a, b, c in ((0, 2, 1), (0, 3, 2)):
        o.append('\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f' % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    os.makedirs(os.path.join(ROOT, 'data', 'base', 'effects'), exist_ok=True)
    open(os.path.join(ROOT, 'data', 'base', 'effects', 'modrr_glowpool.pie'), 'w', encoding='latin-1', newline='\n').write('\n'.join(o) + '\n')
    print('Lichtlache: effects/modrr_glowpool.pie')


if __name__ == '__main__' and (not ONLY or 'glow' in ONLY):
    glow_pool()
