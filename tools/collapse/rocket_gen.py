#!/usr/bin/env python3
"""rocket_gen.py - echtes Raketen-Geschoss (Collapse Protocol).

Nutzer 11.12. 19:02: "Alle Raketen bekommen richtige raketenprojektile statt nur sprites. Die Raketen sollen wie die raketenwerfer in
supreme commander zuerst langsamer sein, dann an geschwindigkeit zunemhmen."

Eigenes Modell im Stil der SupCom-Flugkoerper (nachgebaut, nichts uebernommen): schlanker Rumpf aus Plattensegmenten (helles
Militaergrau mit Fugen), dunkles Heck mit vier gepfeilten Leitwerken, vier kleine Steuerflaechen in der Mitte, gelb-schwarzes
Warnband vor dem Gefechtskopf, spitze Ogive mit Teamfarbe, Suchkopf-Fenster (blau leuchtend), Schubduese mit gluehendem Inneren.
Masse: Laenge 30, Durchmesser 4,4 Einheiten; vorn = -z, Mitte im Ursprung (die Engine dreht das Geschoss in Flugrichtung und
skaliert es je Waffe).

Ausgabe: data/base/effects/modrocket_proj.pie, data/base/modtex/page-2994*
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ep = k.ep
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))

L = 30.0      # Gesamtlaenge
R = 2.2       # Rumpfradius
Z0 = L / 2.0  # Heck bei z = +15, Spitze bei z = -15


def fin(p, mat, ang, root_a, root_b, span, sweep, thick, M_extra=None):
    """gepfeilte Flosse in der Ebene (radial, z): Wurzel von root_a bis root_b (axial ab Heck), Spannweite span, Pfeilung sweep"""
    # Profil im (r, z)-Schnitt: Trapez; als Prisma in Dickenrichtung extrudiert, dann um die Rumpfachse gedreht
    za, zb = Z0 - root_a, Z0 - root_b             # Wurzel: za (hinten) .. zb (vorn)
    # (prism legt das Profil-z gespiegelt auf die Modell-z-Achse)
    prof = [(-za, R - 0.3), (-zb, R - 0.3), (-(zb + sweep * 0.55), R + span), (-(za + sweep * 0.15), R + span)]
    M = ep.mul(ep.M_rz(ang), M_extra if M_extra is not None else ep.M_id())
    # prism: Profil (z, y) zwischen x0 und x1 -> hier: y = radial
    k.prism(p, mat, prof, -thick * 0.5, thick * 0.5, M=M, flags=('edge',))


def build():
    p = k.RRPart('modrocket_proj', 1.2)
    # Rumpf in Abschnitten (axial ab Heck): Duese | Heck | Hauptrumpf | Warnband | Gefechtskopf/Ogive
    k.lathe(p, 'gunmetal', [(0.0, 1.55), (0.25, 1.75), (1.6, 1.95), (1.8, 2.05), (2.0, 0.0)], (0, 0, Z0), axis='-z', sides=18)
    # gluehende Duese (innen)
    k.lathe(p, 'lamp_orange', [(0.05, 0.0), (0.05, 1.35), (0.7, 1.2), (0.9, 0.0)], (0, 0, Z0), axis='-z', sides=14)
    k.lathe(p, 'gunplate', [(1.9, 2.05), (2.2, R), (7.5, R), (7.8, R - 0.12)], (0, 0, Z0), axis='-z', sides=18)
    k.lathe(p, 'uefplate', [(7.7, R - 0.1), (8.0, R), (18.6, R), (18.9, R - 0.1)], (0, 0, Z0), axis='-z', sides=18, flags=('rivets',))
    k.lathe(p, 'hazard', [(18.8, R - 0.08), (19.0, R + 0.02), (20.6, R + 0.02), (20.8, R - 0.08)], (0, 0, Z0), axis='-z', sides=18)
    # Ogive (Teamfarbe) mit stumpfer Spitze
    og = []
    for i in range(9):
        t = i / 8.0
        ax = 20.7 + t * 8.6
        rr = R * math.sqrt(max(0.0, 1.0 - t * t)) * (1.0 - 0.08 * t)
        og.append((ax, max(rr, 0.35)))
    og += [(29.5, 0.32), (29.8, 0.0)]
    k.lathe(p, 'teamc', og, (0, 0, Z0), axis='-z', sides=18)
    # Suchkopf-Fenster an der Spitze
    k.lathe(p, 'lamp_blue', [(29.45, 0.0), (29.45, 0.36), (29.95, 0.0)], (0, 0, Z0), axis='-z', sides=10)
    # vier Leitwerke am Heck (gepfeilt), vier kleine Steuerflaechen in der Mitte (um 45 Grad versetzt)
    for q in range(4):
        a = q * math.pi / 2.0
        fin(p, 'gunplate', a, 1.0, 7.0, 2.7, 2.4, 0.32)
        fin(p, 'uefplate', a + math.pi / 4.0, 12.0, 15.5, 1.0, 0.8, 0.22)
    # Kabelkanal entlang des Rumpfs (kleines Detail, oben)
    k.box(p, 'gunmetal', (-0.35, R - 0.1, Z0 - 17.5), (0.35, R + 0.3, Z0 - 8.5), bevel=0.1, flags=('edge',))
    return p


def main():
    part = build()
    k.build_and_write(part, ROOT, 'page-2994', os.path.join('data', 'base', 'effects', 'modrocket_proj.pie'), atlas=512, maxd=6.0, tc=True,
                      ground=None, stride=1)


if __name__ == '__main__':
    main()
