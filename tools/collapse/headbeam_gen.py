"""headbeam_gen.py - weicher sichtbarer Scheinwerferkegel (Engine modheadlights).

Nutzer 10.12. 22:42: "die scheinwerfer eher wie eine mischung aus dem neuen KKND 3D Remake, und dem Dune 2000 3D Remake wo sie softer
sind. Die farbe bleibt gleich (weiss wie bisher), nur so weich an den kanten und diesmal komplett".

 - modtex/page-2970-modheadbeam.png: Kegel-Textur, u quer (Mitte 0.5), v laengs (0 an der Lampe, 1 am Ende). Heller Kern dicht an der
   Lampe, weicher Querverlauf, der an den Faecherkanten exakt 0 erreicht (keine sichtbare Kante), kein Staubrauschen.
 - effects/modheadbeam_soft.pie: flacher Faecher (die Engine dreht ihn um die Kegelachse zur Kamera), beidseitig, Lampe im Ursprung,
   Laenge 1 nach vorn (-z), am Ende halbe Breite 0.6.

Aufruf: python3 tools/collapse/headbeam_gen.py   (schreibt nach data/base)
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def texture():
    W, H = 128, 256
    u = (np.arange(W) + 0.5) / W
    v = (np.arange(H) + 0.5) / H
    U, V = np.meshgrid(u, v)
    du = np.abs(U - 0.5)
    # quer: Gauss, sicher auf 0 an der Kante
    across = np.exp(-(du / 0.19) ** 2) * (1.0 - smoothstep(0.36, 0.5, du))
    # laengs: kurzes Einblenden an der Lampe (sonst ein harter Punkt), heller Kern vorn, langes weiches Auslaufen
    along = smoothstep(0.0, 0.035, V) * (0.35 * np.exp(-V / 0.07) + 0.65 * np.exp(-V / 0.42)) * (1.0 - smoothstep(0.62, 1.0, V))
    # nahe der Lampe ist der Kegel schmal und dicht: Querverlauf dort etwas enger
    beam = across ** (1.0 + 0.6 * (1.0 - smoothstep(0.0, 0.25, V))) * along
    beam /= beam.max()
    rgb = np.array([238.0, 242.0, 255.0])[None, None, :] * beam[..., None]
    out = os.path.join(ROOT, "modtex", "page-2970-modheadbeam.png")
    Image.fromarray(np.clip(rgb + 0.5, 0, 255).astype(np.uint8), "RGB").save(out)
    return out


def model():
    P = [(-0.02, 0.0, 0.0), (0.02, 0.0, 0.0), (0.6, 0.0, -1.0), (-0.6, 0.0, -1.0)]
    UV = [(0.483, 0.0), (0.517, 0.0), (1.0, 1.0), (0.0, 1.0)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 page-2970-modheadbeam.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    o += ["\t%.3f %.3f %.3f" % p for p in P]
    tris = [(0, 1, 2), (0, 2, 3)]
    tris += [(a, c, b) for a, b, c in tris]
    o.append("POLYGONS %d" % len(tris))
    for a, b, c in tris:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, UV[a][0], UV[a][1], UV[b][0], UV[b][1], UV[c][0], UV[c][1]))
    out = os.path.join(ROOT, "effects", "modheadbeam_soft.pie")
    open(out, "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")
    return out


if __name__ == "__main__":
    print(texture())
    print(model())
