#!/usr/bin/env python3
# Scav-Monstertrucks (Collapse Protocol, Nutzer 10.12. 22:26 "Neue Einheit: Ausgehend von dem design des scavenger Trikes im AR mod, mache
# einen Monster Truck (mit dem MG vom Jeep auf dem Dach und einem Waffenturmplatz. Besser mach zwei Vorschlaege. Die Farbe und Texturen auch
# sehr nahe wie beim Trike ... das typische helle Scavenger Gelb. Und die genieteten Platten wie auf der scav Trike Textur"):
#   A  modscav_monstera.pie  "Kaefig": offener Rohrrahmen wie das Trike, gelbe genietete Dreiecksbleche mit dunklen Scheiben, freiliegender
#                            Motor mit Auspufftoepfen, MG oben auf dem Kaefig, hinten Ladeflaeche mit Turmring
#   B  modscav_monsterb.pie  "Pickup": geschlossenes Fuehrerhaus aus gelben Nietblechen, dunkle Scheiben, Ueberrollbuegel, MG auf dem Dach,
#                            Pritsche mit Turmring
# Beide: riesige Stollenreifen, Federbeine, Rammbuegel, Scheinwerfer. Anschluss 1 = Dach (Jeep-MG), Anschluss 2 = Turmplatz hinten.
# Eigene Modelle und Texturen (nur nach dem Vorbild gestaltet); Rad im Modell wie bei allen Scav-Fahrzeugen (Antrieb BaBaProp).
import math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402
import extparts_gen as ep   # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]

WR, WW = 13.5, 10.0       # Reifen: Radius, Breite
AX = (-23.0, 23.0)        # Achsen (z, vorn negativ)
TX = 17.5                 # Radmitte seitlich
RIDE = 18.0               # Rahmenhoehe


def zp(prof):
    """Profil (z, y) mit z wie im Modell (vorn negativ): k.prism legt das Profil gespiegelt (Profil-z -> Modell -z) - hier ausgleichen
    (Reihenfolge umgedreht, damit der Umlaufsinn gleich bleibt)"""
    return [(-z, y) for (z, y) in prof][::-1]


def wheel(p, x, z):
    s = 1 if x > 0 else -1
    k.cyl(p, 'monstertire', (x - s * WW / 2, WR, z), WR, WW, axis='x' if s > 0 else '-x', sides=22, bevel=2.2)
    k.cyl(p, 'rustpipe', (x - s * WW / 2 - s * 0.6, WR, z), WR * 0.52, WW + 1.2, axis='x' if s > 0 else '-x', sides=14)
    k.cyl(p, 'scavdark', (x + s * (WW / 2 + 0.4), WR, z), WR * 0.22, 1.6, axis='x' if s > 0 else '-x', sides=10)
    # Federbein: Rahmen -> Nabe, Schraubenfeder
    k.bar(p, 'scavdark', (s * 9.0, RIDE + 4.0, z - s * 0.0), (x - s * WW / 2 - 1.0, WR, z), 1.1, 8)
    k.bar(p, 'rustpipe', (s * 10.0, RIDE + 9.0, z + 3.0), (x - s * WW / 2 - 1.5, WR + 2.0, z + 1.0), 1.4, 8)
    for i in range(5):
        t = i / 4.0
        a = (s * 10.0 + (x - s * WW / 2 - 1.5 - s * 10.0) * t, RIDE + 9.0 + (WR + 2.0 - RIDE - 9.0) * t, z + 3.0 - 2.0 * t)
        k.cyl(p, 'scavyellow', (a[0], a[1], a[2]), 2.2, 0.8, axis='y', sides=8)


def chassis(p):
    for s in (-1, 1):
        k.bar(p, 'rustpipe', (s * 9.0, RIDE, -34.0), (s * 9.0, RIDE, 34.0), 1.6, 10)
    for z in (-30.0, -16.0, 0.0, 16.0, 30.0):
        k.bar(p, 'rustpipe', (-9.0, RIDE, z), (9.0, RIDE, z), 1.3, 8)
    for z in AX:
        k.cyl(p, 'scavdark', (-TX + WW / 2, WR, z), 1.6, 2 * (TX - WW / 2), axis='x', sides=10)
        k.box(p, 'scavdark', (-5, WR - 3, z - 4), (5, WR + 3, z + 4), bevel=0.8, flags=())   # Differential
    # Rammbuegel vorn, Stossstange hinten
    for y in (RIDE - 2.0, RIDE + 5.0):
        k.bar(p, 'rustpipe', (-13.0, y, -40.0), (13.0, y, -40.0), 1.5, 10)
    for s in (-1, 1):
        k.bar(p, 'rustpipe', (s * 13.0, RIDE - 2.0, -40.0), (s * 9.0, RIDE, -34.0), 1.4, 8)
        k.bar(p, 'rustpipe', (s * 13.0, RIDE + 5.0, -40.0), (s * 9.0, RIDE + 6.0, -32.0), 1.4, 8)
        k.bar(p, 'rustpipe', (s * 6.0, RIDE - 2.0, -40.0), (s * 6.0, RIDE + 5.0, -40.0), 1.2, 8)
        k.light(p, (s * 10.5, RIDE + 8.5, -40.0), 1.9, 'lamp_white', h=1.5)
        k.light(p, (s * 10.0, RIDE + 3.0, 36.5), 1.3, 'lamp_red', h=1.0)
    k.box(p, 'scavdark', (-12, RIDE - 1.5, 34), (12, RIDE + 2.5, 37), bevel=0.6, flags=())
    for z in AX:
        for s in (-1, 1):
            wheel(p, s * TX, z)


def engine(p, z0, z1, top):
    k.box(p, 'scavdark', (-8.5, RIDE + 1, z0), (8.5, top, z1), bevel=1.2, flags=())
    k.box(p, 'grille', (-7.5, RIDE + 2, z0 - 0.8), (7.5, top - 1.5, z0 + 0.4), bevel=0.4, flags=())
    for i in range(4):   # Zylinderkoepfe / Lufthutze
        k.box(p, 'chrome', (-6 + i * 3.4, top, (z0 + z1) / 2 - 3), (-4 + i * 3.4, top + 2.2, (z0 + z1) / 2 + 3), bevel=0.4, flags=())
    for s in (-1, 1):   # Auspufftoepfe (seitlich hoch)
        k.bar(p, 'rustpipe', (s * 8.5, RIDE + 4, z1 - 3), (s * 11.5, RIDE + 6, z1 - 3), 1.2, 8)
        k.cyl(p, 'scavdark', (s * 11.5, RIDE + 5, z1 - 3), 1.6, top + 12 - RIDE - 5, axis='y', sides=10)
        k.cyl(p, 'black', (s * 11.5, top + 11.5, z1 - 3), 1.2, 0.6, axis='y', sides=10)


def jeep_mg(p, x, y, z):
    """Dach-MG wie beim Scav-Jeep (die Jeep-Waffe hat kein eigenes Modell, das MG gehoert zum Rumpf): Drehzapfen, Gehaeuse,
    Kuehlmantel, Lauf, Patronenkasten, Griffe - zeigt nach vorn"""
    k.cyl(p, 'rustpipe', (x, y, z), 1.0, 4.0, axis='y', sides=8)
    k.box(p, 'scavdark', (x - 1.6, y + 4.0, z - 2.0), (x + 1.6, y + 7.0, z + 5.0), bevel=0.4, flags=())
    k.cyl(p, 'scavdark', (x, y + 5.6, z - 2.0), 1.25, 6.5, axis='-z', sides=10)
    k.cyl(p, 'black', (x, y + 5.6, z - 8.5), 0.6, 5.0, axis='-z', sides=8)
    k.cyl(p, 'scavdark', (x, y + 5.6, z - 13.0), 0.9, 0.8, axis='-z', sides=8)
    k.box(p, 'scavyellow', (x + 1.6, y + 3.2, z - 1.0), (x + 4.4, y + 6.2, z + 2.6), bevel=0.3, flags=())
    for sx in (-1, 1):
        k.bar(p, 'scavdark', (x + sx * 0.9, y + 5.4, z + 5.0), (x + sx * 1.8, y + 4.2, z + 7.2), 0.45, 6)
    k.box(p, 'scavdark', (x - 3.6, y + 4.4, z - 3.2), (x + 3.6, y + 8.6, z - 2.6), bevel=0.3, flags=())   # kleiner Schild


def turret_ring(p, z, y):
    k.cyl(p, 'scavdark', (0, y - 2.5, z), 7.5, 2.5, axis='y', sides=18, bevel=0.6)
    k.cyl(p, 'rustpipe', (0, y - 0.6, z), 8.2, 0.8, axis='y', sides=18)
    k.connector(p, 0.0, y, z)


def monster_a():
    p = k.RRPart('modscav_monstera', 4.0)
    chassis(p)
    engine(p, -36.0, -18.0, RIDE + 12.0)
    # Wanne: Boden + gelbe genietete Dreiecksbleche (Trike-Stil) mit dunklen Scheiben
    k.box(p, 'scavdark', (-11, RIDE + 1, -18), (11, RIDE + 3, 14), bevel=0.8, flags=())
    for s in (-1, 1):
        x = s * 11.5
        prof = [(-18.0, RIDE + 2.0), (14.0, RIDE + 2.0), (14.0, RIDE + 12.0), (-6.0, RIDE + 18.0)]
        k.prism(p, 'scavyellow', zp(prof), x - 0.9, x + 0.9, flags=(), side_mat='scavyellow', side_flags=())
        win = [(-10.0, RIDE + 8.0), (6.0, RIDE + 8.0), (6.0, RIDE + 12.5), (-4.0, RIDE + 15.5)]
        k.prism(p, 'darkglass', zp(win), x + s * 0.9, x + s * 1.3, flags=(), side_mat='darkglass', side_flags=())
    # Sitze, Lenkrad
    k.box(p, 'scavdark', (-8, RIDE + 3, 0), (-1, RIDE + 7, 7), bevel=0.8, flags=())
    k.box(p, 'scavdark', (-8, RIDE + 7, 6), (-1, RIDE + 16, 8), bevel=0.8, flags=())
    k.box(p, 'scavdark', (1, RIDE + 3, 0), (8, RIDE + 7, 7), bevel=0.8, flags=())
    k.box(p, 'scavdark', (1, RIDE + 7, 6), (8, RIDE + 16, 8), bevel=0.8, flags=())
    k.bar(p, 'scavdark', (-4.5, RIDE + 8, -10), (-4.5, RIDE + 12, -6), 0.6, 6)
    k.cyl(p, 'scavdark', (-4.5, RIDE + 12, -6), 3.0, 0.8, axis='-z', sides=14)
    # Kaefig aus Rohren
    top = RIDE + 30.0
    for z in (-12.0, 11.0):
        k.bar(p, 'rustpipe', (-11.0, RIDE + 3, z), (-9.0, top, z), 1.5, 10)
        k.bar(p, 'rustpipe', (11.0, RIDE + 3, z), (9.0, top, z), 1.5, 10)
        k.bar(p, 'rustpipe', (-9.0, top, z), (9.0, top, z), 1.5, 10)
    for s in (-1, 1):
        k.bar(p, 'rustpipe', (s * 9.0, top, -12.0), (s * 9.0, top, 11.0), 1.5, 10)
        k.bar(p, 'rustpipe', (s * 11.0, RIDE + 3, -12.0), (s * 9.0, top, 11.0), 1.1, 8)
        k.bar(p, 'rustpipe', (s * 11.0, RIDE + 12, -18.0), (s * 10.0, RIDE + 22, -12.0), 1.2, 8)
    k.bar(p, 'rustpipe', (-9.0, top, -12.0), (9.0, top, 11.0), 1.1, 8)
    k.box(p, 'scavyellow', (-9.5, top + 0.6, -6.0), (9.5, top + 2.0, 8.0), bevel=0.5, flags=())   # Dachblech (MG-Plattform)
    jeep_mg(p, 0.0, top + 2.0, 1.0)
    k.connector(p, 0.0, top + 7.6, -12.0)                   # 1: Muendung des Dach-MG (Jeep-MG)
    # Ladeflaeche hinten mit Turmring
    k.box(p, 'scavdark', (-12, RIDE + 1, 14), (12, RIDE + 3.5, 35), bevel=0.8, flags=())
    for s in (-1, 1):
        k.box(p, 'scavyellow', (s * 12 - 0.9, RIDE + 3.5, 14), (s * 12 + 0.9, RIDE + 9, 35), bevel=0.4, flags=())
    k.box(p, 'scavyellow', (-12, RIDE + 3.5, 34), (12, RIDE + 9, 35.8), bevel=0.4, flags=())
    turret_ring(p, 25.0, RIDE + 6.0)                        # 2: Turmplatz
    return p


def monster_b():
    p = k.RRPart('modscav_monsterb', 4.0)
    chassis(p)
    engine(p, -37.0, -20.0, RIDE + 9.0)
    # Motorhaube + Fuehrerhaus (Seitenprofil: Haube, schraege Scheibe, Dach, Rueckwand)
    hood = [(-38.0, RIDE + 2.0), (-15.0, RIDE + 2.0), (-15.0, RIDE + 14.0), (-38.0, RIDE + 12.0)]   # konvex (Faecher-Dreiecke)
    cab = [(-15.0, RIDE + 2.0), (8.0, RIDE + 2.0), (8.0, RIDE + 26.0), (-8.0, RIDE + 26.0), (-15.0, RIDE + 14.0)]
    k.prism(p, 'scavyellow', zp(hood), -10.5, 10.5, flags=(), side_mat='scavyellow', side_flags=())
    k.prism(p, 'scavyellow', zp(cab), -11.5, 11.5, flags=(), side_mat='scavyellow', side_flags=())
    # Scheiben: vorn schraeg, seitlich
    ws = [(-15.2, RIDE + 14.4), (-8.3, RIDE + 25.6), (-7.6, RIDE + 25.0), (-14.4, RIDE + 14.2)]
    k.prism(p, 'darkglass', zp(ws), -9.5, 9.5, flags=(), side_mat='darkglass', side_flags=())
    for s in (-1, 1):
        sw = [(-11.0, RIDE + 15.0), (5.0, RIDE + 15.0), (5.0, RIDE + 24.0), (-6.5, RIDE + 24.0)]
        k.prism(p, 'darkglass', zp(sw), s * 11.5, s * 11.5 + s * 0.4, flags=(), side_mat='darkglass', side_flags=())
    # Ueberrollbuegel hinter dem Fuehrerhaus, Dach-MG
    top = RIDE + 26.0
    for s in (-1, 1):
        k.bar(p, 'rustpipe', (s * 11.0, RIDE + 3, 10.0), (s * 10.0, top + 5.0, 10.0), 1.5, 10)
        k.bar(p, 'rustpipe', (s * 10.0, top + 5.0, 10.0), (s * 9.0, top + 1.0, -6.0), 1.2, 8)
    k.bar(p, 'rustpipe', (-10.0, top + 5.0, 10.0), (10.0, top + 5.0, 10.0), 1.5, 10)
    for i in range(3):
        k.light(p, (-5.0 + i * 5.0, top + 6.4, 10.0), 1.4, 'lamp_white', h=1.2)
    k.box(p, 'scavdark', (-6.0, top, -6.0), (6.0, top + 1.5, 5.0), bevel=0.5, flags=())
    jeep_mg(p, 0.0, top + 1.5, -0.5)
    k.connector(p, 0.0, top + 7.1, -13.5)                   # 1: Muendung des Dach-MG (Jeep-MG)
    # Pritsche mit genieteten Bordwaenden, Turmring
    k.box(p, 'scavdark', (-12, RIDE + 1, 9), (12, RIDE + 3.5, 36), bevel=0.8, flags=())
    for s in (-1, 1):
        k.box(p, 'scavyellow', (s * 12 - 0.9, RIDE + 3.5, 9), (s * 12 + 0.9, RIDE + 11, 36), bevel=0.4, flags=())
    k.box(p, 'scavyellow', (-12, RIDE + 3.5, 35), (12, RIDE + 11, 36.8), bevel=0.4, flags=())
    turret_ring(p, 24.0, RIDE + 6.0)                        # 2: Turmplatz
    for z in AX:
        for s in (-1, 1):
            k.box(p, 'scavdark', (s * TX - WW / 2 - 0.5, WR * 2 + 1.0, z - 9), (s * TX + WW / 2 + 0.5, WR * 2 + 2.0, z + 9), bevel=0.5, flags=())
    return p


PARTS = {
    'a': (monster_a, 'page-2977-modscavmonstera', 'data/base/components/bodies/modscav_monstera.pie', 1024),
    'b': (monster_b, 'page-2978-modscavmonsterb', 'data/base/components/bodies/modscav_monsterb.pie', 1024),
}

if __name__ == '__main__':
    for name, (fn, page, out, atlas) in PARTS.items():
        if ONLY and name not in ONLY:
            continue
        k.build_and_write(fn(), ROOT, page, out, atlas=atlas, tc=False)
