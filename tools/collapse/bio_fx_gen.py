#!/usr/bin/env python3
"""bio_fx_gen.py - Pfuetze des Bio-Schleimwerfers (Engine modbio; Nutzer 11.12. 03:54 "Pfuetzen aus dieser gruenen Substanz").
Texturseite data/base/modtex/page-2982-modbiopuddle.png (256 x 256, RGBA): unregelmaessige Lache (Rauschen am Rand), innen giftgruen mit
helleren zaehen Schlieren und kleinen Blasenringen, Rand dunkler und duenn auslaufend. Modell data/base/effects/modbio_puddle.pie: flaches
Viereck x/z -32..32 (beidseitig).
"""
import os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
PAGE = "page-2982-modbiopuddle"
N = 256
rng = np.random.default_rng(2982)


def norm(a):
    return (a - a.min()) / max(1e-6, a.max() - a.min())


def page():
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    x = (xx + 0.5) / N * 2 - 1
    y = (yy + 0.5) / N * 2 - 1
    r = np.hypot(x, y)
    n1 = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 14))
    n2 = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 4))
    shape = 0.78 + 0.22 * (n1 - 0.5) * 2.0          # Rand: wellig
    inside = np.clip((shape - r) / 0.06, 0, 1)
    # Nebenlachen (Spritzer)
    for _ in range(9):
        cx, cy, rr = rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9), rng.uniform(0.04, 0.11)
        if np.hypot(cx, cy) < 0.6:
            continue
        inside = np.maximum(inside, np.clip((rr - np.hypot(x - cx, y - cy)) / 0.03, 0, 1))
    streak = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), (2.0, 9.0)))
    bub = np.zeros((N, N), np.float32)
    for _ in range(26):
        cx, cy, rr = rng.uniform(-0.6, 0.6), rng.uniform(-0.6, 0.6), rng.uniform(0.015, 0.045)
        d = np.hypot(x - cx, y - cy)
        bub = np.maximum(bub, np.clip(1 - np.abs(d - rr) / 0.008, 0, 1))
    edge = np.clip(1 - (shape - r) / 0.18, 0, 1) * inside
    g = 0.55 + 0.35 * streak + 0.25 * n2 + 0.5 * bub
    col = np.stack([0.20 * g, 0.72 * g, 0.08 * g], -1) * (1 - 0.45 * edge[..., None])
    a = inside * (0.62 + 0.25 * streak + 0.13 * bub) * (1 - 0.35 * edge)
    img = np.concatenate([np.clip(col, 0, 1), np.clip(a, 0, 1)[..., None]], -1)
    img[..., :3] = np.where(img[..., 3:4] > 0.003, img[..., :3], np.array([0.3, 0.9, 0.1]))
    Image.fromarray((img * 255).astype(np.uint8), "RGBA").save(os.path.join(ROOT, "modtex", PAGE + ".png"))


def model():
    pts = [(-32, 0, -32), (32, 0, -32), (32, 0, 32), (-32, 0, 32)]
    uv = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    polys = []
    for (a, b, c) in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        polys.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % uv[i] for i in (a, b, c))))
    out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s.png 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    out += ["\t%.3f %.3f %.3f" % p for p in pts]
    out += ["POLYGONS %d" % len(polys)] + polys
    open(os.path.join(ROOT, "effects", "modbio_puddle.pie"), "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    page()
    model()
    print("ok")
