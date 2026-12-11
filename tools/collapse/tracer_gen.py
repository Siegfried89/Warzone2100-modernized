#!/usr/bin/env python3
"""tracer_gen.py - Leuchtspur fuer alle Geschosse (Engine modtracer; Nutzer 11.12. 03:54 "Alle Projektile bekommen jetzt Tracer.
Geschuetzkanonen, MGs, Flak... alle sollen schoen mit leuchtenden Tracern leuchten"; Vorbild ref/1112_0357/tracer_flak_himmel.png:
warm-weisse Leuchtspuren mit langem Schweif).

Texturseite data/base/modtex/page-2980-modtracer.png (64x256, Graustufen + Alpha, wird im Spiel eingefaerbt):
  quer (u) harter heller Kern + weicher Schein, laengs (v) vorne (v=0, Kopf) hell und rund, nach hinten lang auslaufend.
Modell data/base/effects/modtracer_streak.pie: Band x -1..1 quer, y 0 (Schweifende) .. 1 (Kopf), beidseitig.
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
PAGE = "page-2980-modtracer"
W, H = 64, 256


def page():
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    u = (xx + 0.5) / W * 2 - 1
    v = (yy + 0.5) / H           # 0 Kopf (oben im Bild) .. 1 Schweifende
    along = (1 - v) ** 1.8       # nach hinten auslaufend
    head = np.exp(-((v - 0.03) / 0.035) ** 2)   # heller runder Kopf
    width = 0.22 + 0.10 * (1 - v)
    core = np.exp(-(u / width) ** 2 * 3.0)
    halo = np.exp(-(u / 0.85) ** 2 * 2.0) * 0.35
    a = np.clip((core + halo) * (along + head * 0.8), 0, 1)
    a *= np.clip(v / 0.012, 0, 1) * np.clip((1 - np.abs(u)) / 0.1, 0, 1)
    c = np.clip(0.75 + 0.25 * core, 0, 1)
    img = np.stack([c, c, c, a], -1)
    Image.fromarray((img * 255).astype(np.uint8), "RGBA").save(os.path.join(ROOT, "modtex", PAGE + ".png"))


def model():
    pts = [(-1, 0, 0), (1, 0, 0), (1, 1, 0), (-1, 1, 0)]
    uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    polys = []
    for (a, b, c) in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        polys.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % uv[i] for i in (a, b, c))))
    out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s.png 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    out += ["\t%.3f %.3f %.3f" % p for p in pts]
    out += ["POLYGONS %d" % len(polys)] + polys
    with open(os.path.join(ROOT, "effects", "modtracer_streak.pie"), "w") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    page()
    model()
    print("ok")
