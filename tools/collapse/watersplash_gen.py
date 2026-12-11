#!/usr/bin/env python3
"""watersplash_gen.py - Granaten-Einschlaege im Wasser (Engine modwatersplash).

Nutzer 11.12. 03:54: "Granateneinschlagseffekte in Wasser. (Spektakulaer und verschiedene Varianten AAA Qualitaet)"

Eigene Texturseite data/base/modtex/page-2979-modsplash.png (512x512, mit Alpha):
  links (256x512)        Wassersaeule: senkrechte Gischt-Straehnen, unten dicht, oben in Tropfen-Buescheln aufgeloest
  rechts oben (256x256)  Schaumring auf dem Wasser (aufgerissen, mit Schaumflocken innen)
  rechts unten (256x256) Spruehnebel-Wolke (weich, wolkig)
Modelle (alles erzeugt, beidseitig):
  modsplash_column.pie  Saeule, unten verankert: x -32..32, Hoehe 0..128 (wird im Spiel gestreckt und zur Kamera gedreht)
  modsplash_ring.pie    flacher Ring auf der Wasseroberflaeche, x/z -32..32
  modsplash_puff.pie    Nebelwolke als Billboard, -32..32
Aufruf: python3 tools/collapse/watersplash_gen.py
"""
import os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
PAGE = "page-2979-modsplash"
S = 512
rng = np.random.default_rng(2979)


def norm(a):
    return (a - a.min()) / max(1e-6, a.max() - a.min())


def column():
    W, H = 256, 512
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    u = (xx + 0.5) / W * 2 - 1          # -1..1 quer
    v = 1 - (yy + 0.5) / H              # 0 unten .. 1 oben
    # Breite: unten breit, nach oben schmaler, oben wieder etwas auffaechernd (Krone)
    width = 0.80 - 0.42 * v + 0.30 * np.clip((v - 0.72) / 0.28, 0, 1) ** 2
    prof = np.exp(-(u / width) ** 2 * 2.2)
    streak = norm(gaussian_filter(rng.standard_normal((H, W)).astype(np.float32), (26, 1.6)))
    streak2 = norm(gaussian_filter(rng.standard_normal((H, W)).astype(np.float32), (60, 4.0)))
    body = prof * (0.45 + 0.75 * streak) * (0.6 + 0.6 * streak2)
    # oben in Tropfen-Bueschel aufloesen
    clumps = norm(gaussian_filter(rng.standard_normal((H, W)).astype(np.float32), 3.0))
    top = np.clip((v - 0.55) / 0.45, 0, 1)
    body = body * (1 - top) + body * top * np.clip((clumps - 0.45) * 3.0, 0, 1)
    # einzelne Tropfen ganz oben und an den Seiten
    drops = np.zeros((H, W), np.float32)
    for _ in range(260):
        cx = rng.normal(0, 0.45) * W / 2 + W / 2
        cy = H * (1 - min(0.999, abs(rng.normal(0.72, 0.18))))
        r = rng.uniform(1.2, 3.2)
        y0, y1 = int(max(0, cy - 6)), int(min(H, cy + 6))
        x0, x1 = int(max(0, cx - 6)), int(min(W, cx + 6))
        if y1 <= y0 or x1 <= x0:
            continue
        d = np.hypot(xx[y0:y1, x0:x1] - cx, (yy[y0:y1, x0:x1] - cy) * 0.6)
        drops[y0:y1, x0:x1] = np.maximum(drops[y0:y1, x0:x1], np.clip(1 - d / r, 0, 1))
    a = np.clip(body * 1.25, 0, 1)
    a = np.maximum(a, drops * 0.9 * (0.3 + 0.7 * v))
    a *= np.clip(v / 0.04, 0, 1)                     # unten weich in die Wasserflaeche
    a *= np.clip((1 - np.abs(u)) / 0.08, 0, 1)       # Seitenraender frei
    # Farbe: weisse Gischt, im dichten Kern leicht blaugrau (Eigenschatten), Raender heller
    shade = 0.80 + 0.20 * streak - 0.12 * prof * (1 - v)
    col = np.stack([shade * 0.93, shade * 0.97, shade * 1.0], -1)
    return np.concatenate([np.clip(col, 0, 1), a[..., None]], -1)


def ring():
    N = 256
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    x = (xx + 0.5) / N * 2 - 1
    y = (yy + 0.5) / N * 2 - 1
    r = np.hypot(x, y)
    ang = np.arctan2(y, x)
    n = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 2.2))
    n2 = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 7.0))
    wob = 0.012 * np.sin(ang * 7 + 1.3) + 0.010 * np.sin(ang * 13 + 0.4) + 0.05 * (n2 - 0.5)
    band = np.exp(-((r - 0.80 - wob) / 0.075) ** 2)
    inner = np.clip(1 - r / 0.82, 0, 1) * np.clip((n - 0.55) * 2.6, 0, 1) * 0.55
    a = band * (0.35 + 0.85 * n) * (0.6 + 0.5 * n2) + inner
    a *= np.clip((1 - r) / 0.06, 0, 1)
    a = np.clip(a, 0, 1)
    c = 0.86 + 0.14 * n
    col = np.stack([c * 0.94, c * 0.98, c], -1)
    return np.concatenate([col, a[..., None]], -1)


def puff():
    N = 256
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    x = (xx + 0.5) / N * 2 - 1
    y = (yy + 0.5) / N * 2 - 1
    r = np.hypot(x, y)
    n = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 9.0))
    n2 = norm(gaussian_filter(rng.standard_normal((N, N)).astype(np.float32), 3.0))
    a = np.clip(1 - r, 0, 1) ** 1.6 * (0.45 + 0.75 * n) * (0.8 + 0.3 * n2)
    a = np.clip(a * 1.1, 0, 1)
    c = 0.84 + 0.12 * n
    col = np.stack([c * 0.95, c * 0.98, c], -1)
    return np.concatenate([col, a[..., None]], -1)


def page():
    img = np.zeros((S, S, 4), np.float32)
    img[:, 0:256] = column()
    img[0:256, 256:512] = ring()
    img[256:512, 256:512] = puff()
    # Farbe in transparenten Bereichen nicht schwarz auslaufen lassen (sonst dunkle Saeume beim Filtern)
    img[..., :3] = np.where(img[..., 3:4] > 0.002, img[..., :3], 0.9)
    d = os.path.join(ROOT, "modtex")
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8), "RGBA").save(os.path.join(d, PAGE + ".png"))


def quad(pts, uvs):
    """beidseitiges Viereck: Punkte p0..p3, uv je Punkt"""
    polys = []
    for (a, b, c) in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        polys.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % uvs[i] for i in (a, b, c))))
    return pts, polys


def write(name, pts, polys):
    out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s.png 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    out += ["\t%.3f %.3f %.3f" % p for p in pts]
    out += ["POLYGONS %d" % len(polys)] + polys
    d = os.path.join(ROOT, "effects")
    with open(os.path.join(d, name), "w") as f:
        f.write("\n".join(out) + "\n")
    print(name)


def models():
    pts, polys = quad([(-32, 0, 0), (32, 0, 0), (32, 128, 0), (-32, 128, 0)], [(0.0, 1.0), (0.5, 1.0), (0.5, 0.0), (0.0, 0.0)])
    write("modsplash_column.pie", pts, polys)
    pts, polys = quad([(-32, 0, -32), (32, 0, -32), (32, 0, 32), (-32, 0, 32)], [(0.5, 0.0), (1.0, 0.0), (1.0, 0.5), (0.5, 0.5)])
    write("modsplash_ring.pie", pts, polys)
    pts, polys = quad([(-32, -32, 0), (32, -32, 0), (32, 32, 0), (-32, 32, 0)], [(0.5, 1.0), (1.0, 1.0), (1.0, 0.5), (0.5, 0.5)])
    write("modsplash_puff.pie", pts, polys)


if __name__ == "__main__":
    page()
    models()
