#!/usr/bin/env python3
# Biowaffe "Bio-Schleimwerfer" (Collapse Protocol, Nutzer 11.12. 03:54 "Neuer Waffenturm wie in Red Alert 2: Biowaffe ... die wie der Flamer
# schiesst, aber giftgruenen Schleim verschiesst. Die Waffe koennte eine Art Tank sein, der ein Rohr davor hat (das Oelfass koennte man gut
# als den Tank nehmen, mit einem gruenen Biohazard-Symbol drauf). Die ganze Waffe leuchtet leicht giftgruen mit ganz wenig Bloom"):
#   modbio_slimer.pie  liegendes Fass (Oelfass-Form mit Sicken) in Lackgruen, Biogefahr-Zeichen beidseitig, leuchtende Sichtstreifen,
#                      Druckleitung zur Duese, Duese mit leuchtendem Ring vorn. Anschluss 1 = Duesenspitze (Muendung).
# Eigenes Modell (nur nach dem Vorbild gestaltet). Massstab wie der WZ-Flammenwerfer (Rohr bis z -37).
import math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))


def slimer():
    p = k.RRPart('modbio_slimer', 1.2)
    R, L, Y, Z0 = 6.2, 17.0, 6.6, 2.0          # Fass: Halbmesser, Laenge (quer liegend, laengs z), Hoehe der Achse, hinteres Ende
    # Fass liegt laengs (z), Sicken als etwas dickere Ringe, Deckel mit Spundloch
    k.cyl(p, 'biotank', (0.0, Y, Z0 + L), R, L * 0.32, axis='-z', sides=22)
    k.cyl(p, 'biotank', (0.0, Y, Z0 + L * 0.68), R, L * 0.36, axis='-z', sides=22)
    k.cyl(p, 'biotank', (0.0, Y, Z0 + L * 0.32), R, L * 0.32, axis='-z', sides=22)
    for zz in (Z0 + L * 0.33, Z0 + L * 0.67):
        k.cyl(p, 'biotank', (0.0, Y, zz + 0.6), R + 0.45, 1.2, axis='-z', sides=22)
    k.cyl(p, 'rustpipe', (0.0, Y, Z0 + L + 0.6), R * 0.96, 0.6, axis='-z', sides=22)          # hinterer Deckel
    k.cyl(p, 'rustpipe', (0.0, Y, Z0 + 0.0), R * 0.96, 0.6, axis='-z', sides=22)              # vorderer Deckel
    k.cyl(p, 'biotank', (2.4, Y + 3.6, Z0 + L), 1.1, 0.8, axis='z', sides=10)                  # Spund
    # Biogefahr-Schilder beidseitig (flache Bleche, das Zeichen mittig je Flaeche)
    for s_ in (-1, 1):
        k.box(p, 'biohazard', (s_ * (R + 0.05), Y - 3.6, Z0 + L * 0.5 - 4.0), (s_ * (R + 0.45), Y + 3.6, Z0 + L * 0.5 + 4.0), bevel=0.15, flags=())
    # leuchtende Sichtstreifen oben laengs
    for s in (-1, 1):
        k.box(p, 'bioglow', (s * 1.6 - 0.5, Y + R - 0.2, Z0 + 2.0), (s * 1.6 + 0.5, Y + R + 0.5, Z0 + L - 2.0), bevel=0.2, flags=())
    # Halteschellen + Sockel auf dem Turm
    for zz in (Z0 + 3.5, Z0 + L - 3.5):
        k.box(p, 'dgrey', (-R - 0.6, Y - 1.0, zz - 0.8), (R + 0.6, Y + 0.4, zz + 0.8), bevel=0.3, flags=())
        k.box(p, 'dgrey', (-2.5, 0.0, zz - 1.2), (2.5, Y - 1.0, zz + 1.2), bevel=0.4, flags=())
    # Druckleitung: vom vorderen Deckel nach vorn, mit Ventilrad, zur Duese
    k.bar(p, 'rustpipe', (0.0, Y - 1.5, Z0 + 0.2), (0.0, Y - 1.5, -8.0), 1.6, 12)
    k.cyl(p, 'red', (0.0, Y + 0.5, -4.0), 1.8, 0.6, axis='y', sides=12)                        # Ventilrad
    k.bar(p, 'dgrey', (0.0, Y - 1.5, -4.0), (0.0, Y + 0.5, -4.0), 0.4, 6)
    k.bar(p, 'dgrey', (0.0, Y - 1.5, -8.0), (0.0, Y - 1.5, -22.0), 1.9, 14)                   # Rohr
    for zz in (-11.0, -18.0):
        k.cyl(p, 'biotank', (0.0, Y - 1.5, zz + 0.5), 2.4, 1.0, axis='-z', sides=14)           # Rohrschellen
    # Duese: Trichter mit leuchtendem Ring
    k.cyl(p, 'dgrey', (0.0, Y - 1.5, -22.0), 2.2, 5.0, axis='-z', sides=16, r2=3.0)
    k.cyl(p, 'bioglow', (0.0, Y - 1.5, -26.6), 3.05, 0.8, axis='-z', sides=16)
    k.connector(p, 0.0, Y - 1.5, -28.0)
    return p


if __name__ == '__main__':
    k.build_and_write(slimer(), ROOT, 'page-2981-modbioslimer', 'data/base/components/weapons/modbio_slimer.pie', atlas=1024, tc=False)
