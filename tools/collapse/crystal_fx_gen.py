"""crystal_fx_gen.py - Funkeln und Schwebeteilchen der Kristalle (Engine modcrystals).

Nutzer 10.12. 22:26: "Kristalle ... schoen leuchtend gruen. Mit scharfen AAA Partikeleffekten und glowmaps und specmaps. Sie sollen im
untergrund wunderschoen funkeln!"

 - modtex/page-2971-modcrystalfx.png (256 x 128): links ein scharfer vierstrahliger Lichtstern (duenne Strahlen, heller Kern, zwei
   schwache Diagonalstrahlen) fuer das Aufblitzen an Kanten und Spitzen, rechts ein kleiner, scharf begrenzter Leuchtpunkt fuer
   aufsteigende Teilchen. Beide weiss-gruen; die Engine zeichnet sie additiv und toent sie.
 - effects/modcrystal_glint.pie, effects/modcrystal_mote.pie: Billboards (Engine dreht sie zur Kamera), Halbmesser 16.

Aufruf: python3 tools/collapse/crystal_fx_gen.py
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
S = 128


def star():
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64)
    dx = (xx + 0.5 - S / 2) / (S / 2)
    dy = (yy + 0.5 - S / 2) / (S / 2)
    r = np.hypot(dx, dy)
    # Hauptstrahlen: sehr duenn (scharf), zur Spitze auslaufend
    ray_h = np.exp(-(dy / 0.018) ** 2) * np.clip(1 - np.abs(dx), 0, 1) ** 2.2
    ray_v = np.exp(-(dx / 0.018) ** 2) * np.clip(1 - np.abs(dy), 0, 1) ** 2.2
    # Diagonalstrahlen: kuerzer und schwaecher
    d1 = (dx + dy) / np.sqrt(2)
    d2 = (dx - dy) / np.sqrt(2)
    diag = (np.exp(-(d2 / 0.014) ** 2) * np.clip(1 - np.abs(d1) / 0.55, 0, 1) ** 2.5
            + np.exp(-(d1 / 0.014) ** 2) * np.clip(1 - np.abs(d2) / 0.55, 0, 1) ** 2.5) * 0.35
    core = np.clip(1 - r / 0.10, 0, 1) ** 1.4
    halo = np.clip(1 - r / 0.35, 0, 1) ** 3.0 * 0.35
    a = np.clip(ray_h + ray_v + diag + core + halo, 0, 1)
    # Kern weiss, Strahlen leicht gruenlich
    col = np.stack([0.80 + 0.20 * core, np.ones_like(core), 0.82 + 0.18 * core], -1)
    return col * a[..., None]


def mote():
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64)
    dx = (xx + 0.5 - S / 2) / (S / 2)
    dy = (yy + 0.5 - S / 2) / (S / 2)
    r = np.hypot(dx, dy)
    # scharfer Punkt (enger Kern) mit knappem Saum - kein grosser verschwommener Fleck
    core = np.clip(1 - r / 0.22, 0, 1) ** 0.8
    rim = np.clip(1 - r / 0.42, 0, 1) ** 3.5 * 0.45
    a = np.clip(core + rim, 0, 1)
    col = np.stack([0.70 + 0.30 * core, np.ones_like(core), 0.72 + 0.28 * core], -1)
    return col * a[..., None]


def billboard(path, u0, u1, R=16.0):
    pts = [(-R, -R, 0.0), (R, -R, 0.0), (R, R, 0.0), (-R, R, 0.0)]
    uv = [(u0, 1.0), (u1, 1.0), (u1, 0.0), (u0, 0.0)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 page-2971-modcrystalfx.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS 4"]
    o += ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS 4"]
    for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")


if __name__ == "__main__":
    img = np.concatenate([star(), mote()], axis=1)
    Image.fromarray(np.clip(img * 255 + 0.5, 0, 255).astype(np.uint8), "RGB").save(os.path.join(ROOT, "modtex", "page-2971-modcrystalfx.png"))
    billboard(os.path.join(ROOT, "effects", "modcrystal_glint.pie"), 0.0, 0.5)
    billboard(os.path.join(ROOT, "effects", "modcrystal_mote.pie"), 0.5, 1.0)
    print("ok")
