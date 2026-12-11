#!/usr/bin/env python3
"""mushrooms_gen.py - blau leuchtende Pilze fuer den Untergrund (Engine modcrystals, Pilz-Arten).

Nutzer 10.12. 22:26: "Uebrigens, wie in blackreach blau leuchtende Pilze hinzufuegen."

Eigene Modelle (alles erzeugt): glatt schattierte Drehkoerper (weiche Normalen), Stiel leicht gebogen.
  modshroom_small.pie   Gruppe aus 7 kleinen Pilzen (10-26 hoch) - in Gaengen an den Waenden, oft
  modshroom_medium.pie  3 mittlere Pilze (40-75 hoch) mit breiten Hueten
  modshroom_giant.pie   Riesenpilz (~230 hoch, Hut ~70 Halbmesser) wie in Blackreach, mit zwei kleinen am Fuss - selten, in grossen Hoehlen
Texturseite data/base/modtex/page-2972-modshroom{,_spec,_glow}.png:
  links Hut-Oberseite (tiefblau mit hellen Punkten, leuchtet), Mitte Lamellen (Unterseite, hell tuerkis leuchtend), rechts Stiel
  (blassblau-weiss, faserig, Fuss dunkler).
Aufruf: python3 tools/collapse/mushrooms_gen.py
"""
import math, os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
PAGE = "page-2972-modshroom"
TW, TH = 768, 256
rng = np.random.default_rng(2972)
CAP_U = (0.0, 1 / 3)
GILL_U = (1 / 3, 2 / 3)
STEM_U = (2 / 3, 1.0)


def page():
    col = np.zeros((TH, TW, 3), np.float32)
    spec = np.zeros((TH, TW), np.float32)
    glow = np.zeros((TH, TW, 3), np.float32)
    W = TW // 3
    yy, xx = np.mgrid[0:TH, 0:W].astype(np.float32)
    v = yy / (TH - 1)          # 0 Mitte/oben .. 1 Rand/unten
    n = gaussian_filter(rng.standard_normal((TH, W)).astype(np.float32), 6)
    n = (n - n.min()) / (n.max() - n.min())
    # Hut oben: tiefblau zur Mitte, heller zum Rand, leuchtende Punkte
    # (Nutzer 11.12. 03:54 "weniger cartoonisch ... mehr nach Blackreach"): Hut oben gedeckt (dunkles Blaugrau, zum Rand fahl tuerkis),
    # feine radiale Adern statt grosser weisser Punkte; das Leuchten kommt vor allem von unten (Lamellen) und aus wenigen Adern
    cap = np.array([0.07, 0.10, 0.14]) * (1 - v[..., None]) + np.array([0.22, 0.34, 0.42]) * v[..., None]
    cap = cap * (0.80 + 0.35 * n[..., None])
    veins = np.clip(1 - np.abs(np.sin(xx / W * 2 * np.pi * 23 + n * 6.0)) / 0.08, 0, 1) * np.clip((v - 0.25) / 0.6, 0, 1)
    spots = np.zeros((TH, W), np.float32)
    for _ in range(18):
        cx, cy, r = rng.uniform(0, W), rng.uniform(TH * 0.3, TH * 0.9), rng.uniform(1.5, 3.5)
        d = np.hypot(np.minimum(np.abs(xx - cx), W - np.abs(xx - cx)), yy - cy)
        spots = np.maximum(spots, np.clip(1 - d / r, 0, 1) ** 0.7)
    cap = cap * (1 - 0.35 * veins[..., None]) + np.array([0.30, 0.62, 0.72]) * 0.35 * veins[..., None]
    cap = cap * (1 - spots[..., None]) + np.array([0.45, 0.78, 0.85]) * spots[..., None]
    col[:, 0:W] = cap
    spec[:, 0:W] = 0.45 + 0.2 * spots + 0.1 * veins      # feucht glaenzend
    glow[:, 0:W] = np.array([0.02, 0.08, 0.16]) * (0.3 + 0.7 * v[..., None]) + veins[..., None] * np.array([0.08, 0.30, 0.40]) + spots[..., None] * np.array([0.25, 0.55, 0.65])
    # Lamellen: helle tuerkise Streifen quer (u), zum Stiel dunkler
    gill = 0.5 + 0.5 * np.cos(xx / W * 2 * np.pi * 48)
    gcol = np.array([0.12, 0.38, 0.52]) * (0.55 + 0.45 * gill[..., None]) * (0.5 + 0.5 * v[..., None])
    col[:, W:2 * W] = gcol
    spec[:, W:2 * W] = 0.25
    glow[:, W:2 * W] = np.array([0.20, 0.70, 0.90]) * (0.35 + 0.65 * gill[..., None]) * (0.3 + 0.7 * v[..., None])
    # Stiel: blassblau-weiss, Fasern laengs, Fuss (v=1) dunkler
    fib = gaussian_filter(rng.standard_normal((TH, W)).astype(np.float32), (14, 1.2))
    fib = (fib - fib.min()) / (fib.max() - fib.min())
    stem = np.array([0.52, 0.58, 0.62]) * (0.8 + 0.3 * fib[..., None]) * (1 - 0.55 * v[..., None] ** 2)
    col[:, 2 * W:] = stem
    spec[:, 2 * W:] = 0.3
    glow[:, 2 * W:] = np.array([0.10, 0.25, 0.45]) * (1 - v[..., None]) * 0.8
    d = os.path.join(ROOT, "modtex")
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + ".png"))
    Image.fromarray((np.clip(spec, 0, 1) * 255).astype(np.uint8)).convert("RGB").save(os.path.join(d, PAGE + "_spec.png"))
    Image.fromarray((np.clip(glow, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + "_glow.png"))


class Mesh:
    def __init__(self):
        self.P, self.N, self.F = [], [], []   # F: (a, b, c, uvs)

    def add(self, p, n):
        self.P.append(tuple(float(c) for c in p))
        ln = np.linalg.norm(n)
        self.N.append(tuple(float(c) for c in (np.asarray(n) / (ln if ln > 1e-9 else 1))))
        return len(self.P) - 1


def lathe(m, profile, urange, origin, bend, seg=14, vrange=(0.0, 1.0)):
    """profile: [(r, y)] von unten nach oben (oder innen nach aussen); Normalen aus dem Profil (weich); bend: x-Versatz = bend * y^2"""
    ox, oy, oz = origin
    rings = []
    npf = len(profile)
    for i, (r, y) in enumerate(profile):
        # Profil-Tangente -> Normale im (r, y)-Schnitt
        a = profile[max(0, i - 1)]; b = profile[min(npf - 1, i + 1)]
        tr, ty = b[0] - a[0], b[1] - a[1]
        nr, ny = ty, -tr                 # 90 Grad gedreht (aussen, wenn das Profil nach oben laeuft)
        ring = []
        for k in range(seg + 1):
            ang = 2 * math.pi * k / seg
            c, s = math.cos(ang), math.sin(ang)
            px = ox + r * c + bend * y * y
            p = (px, oy + y, oz + r * s)
            n = (nr * c, ny, nr * s)
            u = urange[0] + (urange[1] - urange[0]) * (0.02 + 0.96 * k / seg)
            vv = vrange[0] + (vrange[1] - vrange[0]) * i / (npf - 1)
            ring.append((m.add(p, n), (u, vv)))
        rings.append(ring)
    for i in range(npf - 1):
        for k in range(seg):
            (a, ua), (b, ub) = rings[i][k], rings[i][k + 1]
            (c, uc), (d, ud) = rings[i + 1][k + 1], rings[i + 1][k]
            m.F.append((a, b, c, (ua, ub, uc)))   # beim Schreiben umgedreht (write_pie)
            m.F.append((a, c, d, (ua, uc, ud)))


def mushroom(m, base, height, cap_r, stem_r, bend):
    bx, by, bz = base
    # Stiel (unten dicker), Profil nach oben: Normalen zeigen nach aussen
    stem = [(stem_r * 1.35, -2), (stem_r * 1.1, height * 0.1), (stem_r, height * 0.5), (stem_r * 0.9, height * 0.92)]
    lathe(m, stem, STEM_U, base, bend / max(height, 1) ** 2, vrange=(1.0, 0.0))   # Versatz oben = bend
    top = height * 0.92
    off = bend / max(height, 1) ** 2 * top * top
    capb = (bx + off, by + top, bz)
    # Lamellen-Unterseite: von innen (am Stiel) nach aussen zum Rand, etwas abfallend - Profil nach aussen, Normale nach unten
    under = [(stem_r * 0.9, 0.0), (cap_r * 0.5, -cap_r * 0.04), (cap_r, -cap_r * 0.16)]
    lathe(m, under, GILL_U, capb, 0.0, vrange=(0.0, 1.0))
    # Hut-Oberseite: vom Rand nach oben zur Mitte (Kuppel), Normale nach aussen/oben
    dome = [(cap_r, -cap_r * 0.16), (cap_r * 1.02, -cap_r * 0.02), (cap_r * 0.92, cap_r * 0.18), (cap_r * 0.7, cap_r * 0.36),
            (cap_r * 0.4, cap_r * 0.48), (cap_r * 0.05, cap_r * 0.52)]
    lathe(m, dome, CAP_U, capb, 0.0, vrange=(1.0, 0.0))


def write_pie(m, name):
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s.png 0 0" % PAGE, "SPECULARMAP 0 %s_spec.png" % PAGE, "LEVELS 1", "LEVEL 1",
         "POINTS %d" % len(m.P)]
    L += ["\t%.2f %.2f %.2f" % p for p in m.P]
    L.append("NORMALS %d" % len(m.F))
    # WZ-Vorderseite: aussen gegen den Uhrzeigersinn (Volumen positiv) - die Dreiecke oben laufen andersherum, daher (a, c, b)
    L += ["\t" + " ".join("%.4f %.4f %.4f" % m.N[i] for i in (a, c, b)) for (a, b, c, _) in m.F]
    L.append("POLYGONS %d" % len(m.F))
    L += ["\t200 3 %d %d %d " % (a, c, b) + " ".join("%.5f %.5f" % uv for uv in (uvs[0], uvs[2], uvs[1])) for (a, b, c, uvs) in m.F]
    path = os.path.join(ROOT, "features", name)
    open(path, "w").write("\n".join(L) + "\n")
    print(name, "Punkte", len(m.P), "Dreiecke", len(m.F))


def group(seed, count, spread, hmin, hmax):
    r = np.random.default_rng(seed)
    m = Mesh()
    for i in range(count):
        ang, rad = r.uniform(0, 2 * math.pi), spread * math.sqrt(r.random())
        h = r.uniform(hmin, hmax) * (1.25 if i == 0 else 1.0)
        mushroom(m, (math.cos(ang) * rad, 0, math.sin(ang) * rad), h, h * r.uniform(0.38, 0.55), h * r.uniform(0.07, 0.10), r.uniform(-0.18, 0.18) * h)
    return m


if __name__ == "__main__":
    page()
    write_pie(group(1, 7, 22, 10, 26), "modshroom_small.pie")
    write_pie(group(2, 3, 30, 40, 75), "modshroom_medium.pie")
    g = Mesh()
    mushroom(g, (0, 0, 0), 230, 72, 14, 30)
    mushroom(g, (34, 0, 18), 52, 22, 5, -8)
    mushroom(g, (-26, 0, -30), 36, 15, 4, 6)
    write_pie(g, "modshroom_giant.pie")
