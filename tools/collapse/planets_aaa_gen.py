"""planets_aaa_gen.py - baut planetgen.c und erzeugt die Planeten-Texturen fuer modtex/ (Nutzer 11.12. 03:54: "die saturnringe und
alle Planeten unbedingt auf AAA Qualitaet bringen").

Gasriesen/Felskoerper werden doppelt so gross gerechnet und verkleinert (saubere Kanten der feinen Wirbel und Krater).
  modtex/space-{saturn,jupiter,neptune,uranus}.png   2048 x 1024 RGB
  modtex/space-{mars,moon}.png                       2048 x 1024 RGBA (Alpha = Hoehe, der Shader rechnet daraus das Relief)
  modtex/space-earth.png                             2048 x 1024 RGBA (Alpha: Meer 0 = spiegelt, Land 0,25..1 = Stadtlichter bei Nacht)
  modtex/space-earth-clouds.png                      2048 x 1024 RGBA (weiss, Alpha = Wolkendichte; eigene Kugel knapp ueber der Erde)
  modtex/space-sun.png                               1024 x 512  RGB
  modtex/space-rings.png                             4096 x 4    RGBA (u = 1,24 .. 2,25 Planetenradien, Alpha = Deckkraft)
  modtex/space-glow.png                              512 x 512   RGBA Atmosphaeren-Schein um die Scheibe (Rand bei 1/1,3 des Quadrats),
                                                     zur Lichtseite (+u) kraeftig, auf der Nachtseite nur ein Hauch
Aufruf: python3 tools/collapse/planets_aaa_gen.py [nur-diese ...]
"""
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "data", "base", "modtex")

# Art, Rechengroesse, Ausgabegroesse, Kanaele
JOBS = [
    ("jupiter", (4096, 2048), (2048, 1024), 3),
    ("saturn", (4096, 2048), (2048, 1024), 3),
    ("neptune", (4096, 2048), (2048, 1024), 3),
    ("uranus", (4096, 2048), (2048, 1024), 3),
    ("mars", (4096, 2048), (2048, 1024), 4),
    ("moon", (4096, 2048), (2048, 1024), 4),
    ("sun", (2048, 1024), (1024, 512), 3),
    ("rings", (4096, 4), (4096, 4), 4),
    ("earth", (4096, 2048), (2048, 1024), 4),
    ("clouds", (4096, 2048), (2048, 1024), 4),
]
# Dateiname, falls er nicht der Art entspricht
NAMES = {"clouds": "earth-clouds"}


def glow():
    n = 512
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    u = (x + 0.5) / n * 2 - 1
    v = 1 - (y + 0.5) / n * 2
    rho = np.sqrt(u * u + v * v)
    cth = np.where(rho > 1e-6, u / np.maximum(rho, 1e-6), 0)
    r0 = 1 / 1.3
    lit = 0.05 + 0.95 * np.clip((cth + 0.35) / 1.35, 0, 1) ** 1.5
    out_ = np.exp(-(rho - r0) / 0.035) * 0.85 + np.exp(-(rho - r0) / 0.11) * 0.35
    inner = np.exp(-(r0 - rho) / 0.010) * 0.55
    a = np.where(rho >= r0, out_, inner) * lit
    a *= np.clip((1 - rho) / 0.08, 0, 1)
    rgba = np.zeros((n, n, 4), np.uint8)
    rgba[..., :3] = 255
    rgba[..., 3] = np.clip(a * 255 + 0.5, 0, 255).astype(np.uint8)
    dst = os.path.join(OUT, "space-glow.png")
    Image.fromarray(rgba, "RGBA").save(dst)
    print(dst)


def main():
    want = set(sys.argv[1:])
    if not want or "glow" in want:
        glow()
    tmp = tempfile.mkdtemp(prefix="planetgen")
    exe = os.path.join(tmp, "planetgen")
    subprocess.check_call(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", os.path.join(HERE, "planetgen.c"), "-o", exe, "-lm"])
    for kind, (w, h), (ow, oh), ch in JOBS:
        if want and kind not in want:
            continue
        raw = os.path.join(tmp, kind + ".raw")
        subprocess.check_call([exe, kind, raw, str(w), str(h)])
        im = Image.frombytes("RGBA" if ch == 4 else "RGB", (w, h), open(raw, "rb").read())
        if (ow, oh) != (w, h):
            im = im.resize((ow, oh), Image.LANCZOS)
        dst = os.path.join(OUT, "space-%s.png" % NAMES.get(kind, kind))
        im.save(dst)
        os.remove(raw)
        print(dst, im.size, os.path.getsize(dst) // 1024, "KB")


if __name__ == "__main__":
    main()
