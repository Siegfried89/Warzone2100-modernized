#!/usr/bin/env python3
# SupCom-Fabrik (Collapse Protocol, Nutzer 10.12. 22:26 "Die Fabrik soll wie bei supreme commander mit laserstrahlen das Fahrzeug direkt vor
# der Fabrik bauen. Dazu eine Rampe wie bei supreme commander vor der Fabrik, am besten die fabrik auch auf die Rampe setzen ... Die Metallrampe
# soll schoen sein, detailliert, und zur Art Revolution Fabrik passen. Ausserdem wieder Sicherheitstreifen an den breiten enden. Die Rampe soll
# rechts und links runtergehen."; Vorbild-Bilder 11.12. 03:56 w/ref/1112_0357/fabrik_supcom_*.png):
#   structs/modfac_ramp.pie      Plattform unter der Halle + Deck davor (dunkle Bodenplatten mit hellen Fugen), links und rechts gerippte
#                                Rampen nach unten mit Warnstreifen an der unteren Kante, Frontblende mit Lueftungsgittern, Eckleuchten
#   structs/modfac_interior.pie  Halle innen hinter dem Rolltor (die Engine zieht sie auf die Torbreite)
#   structs/modfac_emitter.pie   Laserduese ueber dem Tor (die Engine setzt zwei je Tor)
# Masse in Modell-Einheiten wie die Projekt-Fabrik (Spiel zeigt sie in 75 %): Grundflaeche +-256, Plattform 20 hoch, Hallenfront z = 46.
# Eigene Modelle, keine fremden Vorlagen (nur Form-Ideen nach den Bildern).
import math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402
import extparts_gen as ep   # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]

H = 20.0        # Plattform-Hoehe (wie w/ar/arfactory.py)
XD = 190.0      # Deck halbe Breite
XR = 250.0      # Rampenfuss
ZF = -250.0     # Deck-Vorderkante
ZH = 40.0       # unter der Halle beginnt die hintere Plattform
ZB = 250.0
RY90 = ep.M_ry(math.pi / 2)


def slope(p, side):
    """gerippte Rampe an der Seite side (-1 links, +1 rechts): von der Deckkante (y = H) nach aussen auf den Boden"""
    s = side
    # Profil (Modell-x, Hoehe), entlang der Tiefe ZF..ZH ausgezogen (M_ry(90): Profil-z -> Modell-x, Auszug x -> Modell -z)
    prof = [(s * XD, 0.0), (s * XR, 0.0), (s * XR, 0.8), (s * XD, H)]
    if s < 0:
        prof = prof[::-1]
    k.prism(p, 'ribbed', prof, -ZH, -ZF, M=RY90, flags=(), side_mat='dgrey', side_flags=())
    # Warnstreifen am Fuss (an den breiten Enden der Rampe): flacher Keil knapp ueber der Rampenflaeche
    x0, x1 = s * (XR + 1.0), s * (XR - 14.0)
    y1 = (abs(x1) - XR) / (XD - XR) * H + 0.5
    band = [(x0, 0.0), (x1, 0.0), (x1, y1), (x0, 1.3)]
    if s < 0:
        band = band[::-1]
    k.prism(p, 'hazard', band, -ZH + 2.0, -ZF - 2.0, M=RY90, flags=(), side_mat='hazard', side_flags=())
    # Seitenwange zwischen Rampe und hinterer Plattform (die Rampe endet vor der Halle an einer Stufe)
    k.box(p, 'dgrey', (min(s * XD, s * XR), 0, ZH - 4), (max(s * XD, s * XR), H + 1.5, ZH + 2), bevel=1.0, flags=())
    # Fuehrungsschienen links und rechts der Rampe (Kantenschutz)
    for z in (ZF + 6.0, ZH - 10.0):
        k.bar(p, 'steel', (s * XD, H + 1.0, z), (s * (XR - 2.0), 2.0, z), 1.6, 8)


def ramp():
    p = k.RRPart('modfac_ramp', 8.0)
    # hintere Plattform (unter Halle und Silos) und Deck davor
    k.box(p, 'deck', (-XR, 0, ZH), (XR, H, ZB), bevel=2.0, flags=())
    k.box(p, 'deck', (-XD, 0, ZF), (XD, H, ZH + 2), bevel=2.0, flags=())
    for s in (-1, 1):
        slope(p, s)
    # Frontblende: Warnstreifen an der Oberkante, Lueftungsgitter, Stossleiste
    k.box(p, 'hazard', (-XD + 2, H - 3.5, ZF - 0.8), (XD - 2, H - 0.6, ZF + 0.6), bevel=0.4, flags=())
    for i in range(6):
        x = -XD + 30 + i * (2 * XD - 60) / 5.0
        k.box(p, 'grille', (x - 20, 3.5, ZF - 0.6), (x + 20, 12.5, ZF + 1.0), bevel=0.6, flags=())
    k.box(p, 'steel', (-XD + 1, 0, ZF - 2.2), (XD - 1, 2.6, ZF + 1.0), bevel=0.6, flags=())
    # Seitenschuerzen der hinteren Plattform mit Paneelen
    for s in (-1, 1):
        for z0 in range(int(ZH) + 10, int(ZB) - 20, 52):
            k.box(p, 'dgrey', (s * XR - 1.0, 4, z0), (s * XR + 1.0, H - 4, z0 + 44), bevel=0.5, flags=('rivets',))
    for z in (ZB - 1.0,):
        k.box(p, 'hazard', (-XR + 4, H - 3.5, z - 0.6), (XR - 4, H - 0.6, z + 0.8), bevel=0.4, flags=())
    # Bodenlinien: Bauplatz-Umrandung quer ueber das Deck (helle Fuehrungslinien nach links und rechts zu den Rampen)
    for z in (-205.0, -35.0):
        k.box(p, 'lgrey', (-XD + 6, H, z - 1.2), (XD - 6, H + 0.35, z + 1.2), flags=())
    # Pfeile auf den Rampen hinunter (Ausfahrt)
    for s in (-1, 1):
        for z in (-160.0, -80.0):
            ax = s * (XD + 22.0)
            y = H - (22.0 / (XR - XD)) * H + 0.6
            M = ep.mul(ep.M_t(ax, y, z), ep.M_rz(-s * math.atan2(H, XR - XD)), ep.M_ry(math.pi if s < 0 else 0.0))   # Spitzen zeigen hinunter
            k.box(p, 'arrows', (-10, 0, -9), (10, 0.5, 9), M=M, flags=())
    # Eckleuchten (blau) und Antennen mit roten Warnlichtern an den vorderen Ecken
    for s in (-1, 1):
        k.box(p, 'dgrey', (s * XD - 7, H, ZF + 2), (s * XD + 7, H + 6, ZF + 16), bevel=1.2, flags=())
        k.light(p, (s * XD, H + 6, ZF + 9), 3.2, 'lamp_blue', h=2.0)
        k.bar(p, 'steel', (s * (XD - 4), H + 6, ZF + 13), (s * (XD - 4), H + 34, ZF + 13), 0.9, 6)
        k.light(p, (s * (XD - 4), H + 34, ZF + 13), 1.6, 'lamp_red', h=2.0)
        k.light(p, (s * (XR - 3), 0.8, ZF + 4), 2.2, 'lamp_orange', h=1.2)
        k.light(p, (s * (XR - 3), 0.8, ZH - 14), 2.2, 'lamp_orange', h=1.2)
    return p


def interior():
    """Halle innen (eine Torbreite 70, Hoehe 100, Tiefe 80; z = 0 an der Torebene, nach hinten +z)"""
    p = k.RRPart('modfac_interior', 6.0)
    W, Hh, D = 35.0, 100.0, 80.0
    k.box(p, 'deck', (-W, -1.0, 0), (W, 0.0, D), flags=())
    k.box(p, 'dgrey', (-W, 0, D - 3), (W, Hh, D), bevel=0.6, flags=('rivets',))
    k.box(p, 'dgrey', (-W - 2.5, 0, 0), (-W, Hh, D), bevel=0.5, flags=('rivets',))
    k.box(p, 'dgrey', (W, 0, 0), (W + 2.5, Hh, D), bevel=0.5, flags=('rivets',))
    k.box(p, 'dgrey', (-W - 2.5, Hh, 0), (W + 2.5, Hh + 3, D), flags=())
    # Deckenlicht, Laufkatze, Greifarme an den Waenden, Kontrollleuchten hinten
    k.box(p, 'lamp_white', (-W + 6, Hh - 1.5, 10), (W - 6, Hh, 14), flags=())
    k.box(p, 'lamp_white', (-W + 6, Hh - 1.5, D - 20), (W - 6, Hh, D - 16), flags=())
    k.box(p, 'steel', (-W + 2, Hh - 8, 30), (W - 2, Hh - 4, 36), bevel=0.6, flags=())
    k.box(p, 'dgrey', (-8, Hh - 18, 28), (8, Hh - 8, 38), bevel=1.0, flags=())
    for s in (-1, 1):
        k.box(p, 'dgrey', (s * (W - 2) - 5, 40, 30), (s * (W - 2) + 5, 52, 46), bevel=1.0, flags=())
        k.bar(p, 'chrome', (s * (W - 6), 50, 38), (s * (W - 18), 34, 30), 2.2, 8)
        k.bar(p, 'chrome', (s * (W - 18), 34, 30), (s * (W - 20), 22, 22), 1.8, 8)
        k.light(p, (s * (W - 20), 22, 22), 1.4, 'lamp_blue', h=1.5)
    for i in range(5):
        k.light(p, (-20 + i * 10, 70, D - 3.2), 1.3, 'lamp_orange' if i % 2 else 'lamp_blue', h=1.0)
    k.box(p, 'hazard', (-W, 0, 0.5), (W, 0.4, 5.0), flags=())
    return p


def emitter():
    """Laserduese ueber dem Tor: Gehaeuse an der Fassade, Lauf nach vorn unten geneigt, leuchtende Spitze"""
    p = k.RRPart('modfac_emitter', 3.0)
    k.box(p, 'dgrey', (-7, 0, 0), (7, 10, 9), bevel=1.2, flags=())
    k.box(p, 'steel', (-8, 3, -1), (8, 7, 1), bevel=0.4, flags=())
    M = ep.mul(ep.M_t(0, 4.0, -2.0), ep.M_rx(-math.radians(35.0)))
    k.cyl(p, 'chrome', (0, 0, 0), 2.6, 16.0, axis='-z', sides=12, M=M)
    k.cyl(p, 'dgrey', (0, 0, -2.0), 3.6, 4.0, axis='-z', sides=12, M=M)
    k.cyl(p, 'lamp_blue', (0, 0, -16.0), 2.0, 2.0, axis='-z', sides=12, M=M)
    k.box(p, 'hazard', (-7, 9.6, 0), (7, 10.2, 9), flags=())
    return p


PARTS = {
    'ramp': (ramp, 'page-2974-modfacramp', 'data/base/structs/modfac_ramp.pie', 2048),
    'interior': (interior, 'page-2975-modfacinterior', 'data/base/structs/modfac_interior.pie', 512),
    'emitter': (emitter, 'page-2976-modfacemitter', 'data/base/structs/modfac_emitter.pie', 256),
}

if __name__ == '__main__':
    for name, (fn, page, out, atlas) in PARTS.items():
        if ONLY and name not in ONLY:
            continue
        k.build_and_write(fn(), ROOT, page, out, atlas=atlas, tc=False)
