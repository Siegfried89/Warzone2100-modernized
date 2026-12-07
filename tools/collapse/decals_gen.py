#!/usr/bin/env python3
# Boden-Decals wie Supreme Commander (Collapse Protocol, 07.12.): acht Sorten in einem Atlas 2048x1024 (4 x 2 Felder zu 512).
# Die Decals werden im Spiel MULTIPLIKATIV ueber den fertig beleuchteten Boden gelegt (moddecals.cpp, moddecal.frag):
#   page-2923-moddecal.png     RGB = Faktor auf die Bodenfarbe (1 = unveraendert, dunkler = Risse/Erde/Fels), A = Deckung
#   page-2923-moddecal_nm.png  Normalenkarte (Relief: im Spiel je nach Sonnenstand hell/dunkel)
# Schatten, Wolken und Tageslicht des Bodens bleiben so automatisch erhalten.
# Sorten: 0 Risse, 1 Geroell, 2 Felsplatte, 3 Erdfleck, 4 Erosionsrinnen, 5 Brandfleck, 6 Sandwellen, 7 Pflanzenfleck
import os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, distance_transform_edt

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
S = 512
rng = np.random.default_rng(2923)
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def fbm(octaves=5, base=4, persist=0.5, seed=0):
    r = np.random.default_rng(seed)
    out = np.zeros((S, S), np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        n = base * 2 ** o
        g = r.standard_normal((n + 1, n + 1)).astype(np.float32)
        img = np.asarray(Image.fromarray(g).resize((S, S), Image.BICUBIC))
        out += amp * img
        tot += amp
        amp *= persist
    out /= tot
    return (out - out.min()) / (out.max() - out.min() + 1e-6)


def blob(seed, soft=0.18, rough=0.35):
    """unregelmaessige runde Deckungsmaske, weich zum Rand"""
    d = np.sqrt((xx - 0.5) ** 2 + (yy - 0.5) ** 2) * 2
    n = fbm(5, 3, 0.55, seed)
    edge = d + (n - 0.5) * rough
    return 1 - smooth(1 - soft * 2.5, 1.0, edge)


def voronoi_edges(n, seed, jitter=1.0):
    r = np.random.default_rng(seed)
    pts = r.random((n, 2)).astype(np.float32)
    # Kacheln um die Mitte, damit die Raender sauber sind
    d1 = np.full((S, S), 9.0, np.float32)
    d2 = np.full((S, S), 9.0, np.float32)
    for p in pts:
        d = np.sqrt((xx - p[0]) ** 2 + (yy - p[1]) ** 2)
        m = d < d1
        d2 = np.where(m, d1, np.minimum(d2, d))
        d1 = np.where(m, d, d1)
    return d2 - d1


def normal_from(h, k):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * k
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * k
    n = np.stack([-gx, gy, np.ones_like(gx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def cell(kind):
    """liefert (Faktor RGB 0..1, Deckung 0..1, Hoehe)"""
    if kind == 0:   # Risse: Netz duenner dunkler Linien
        e = voronoi_edges(26, 11)
        w = 0.006 + 0.004 * fbm(4, 6, 0.5, 12)
        crack = 1 - smooth(0.0, w, e)
        crack = np.maximum(crack, 0.6 * (1 - smooth(0.0, w * 0.5, voronoi_edges(70, 13))))
        a = crack * blob(14, 0.3, 0.45)
        f = np.stack([0.42 + 0 * a, 0.38 + 0 * a, 0.35 + 0 * a], -1)
        return f, np.clip(a, 0, 1), -crack * 0.6
    if kind == 1:   # Geroell: Steine kaum abgedunkelt (das Relief macht sie plastisch), dunkle Fugen und Schattenkraenze ringsum
        h = np.zeros((S, S), np.float32)
        stone_m = np.zeros((S, S), np.float32)
        ring = np.zeros((S, S), np.float32)
        r = np.random.default_rng(21)
        cover = blob(22, 0.35, 0.5)
        for i in range(520):
            cx, cy = r.random(2)
            if cover[int(cy * (S - 1)), int(cx * (S - 1))] < r.random() * 0.9:
                continue
            rad = (0.006 + 0.024 * r.random() ** 2.0)
            ex = 0.6 + 0.8 * r.random()
            ang = r.random() * np.pi
            dx, dy = xx - cx, yy - cy
            u = (dx * np.cos(ang) + dy * np.sin(ang)) / (rad * ex)
            v = (-dx * np.sin(ang) + dy * np.cos(ang)) / rad
            d = u * u + v * v
            stone = np.clip(1 - d, 0, 1)
            h = np.maximum(h, np.sqrt(stone) * rad * 55)
            stone_m = np.maximum(stone_m, smooth(0.0, 0.25, stone))
            ring = np.maximum(ring, smooth(1.0, 1.9, 1.9 - d) * (1 - smooth(0.0, 0.25, stone)))
        tone = 0.9 + 0.1 * fbm(3, 20, 0.5, 23)
        fac = np.where(stone_m > 0.5, tone, 0.55 + 0.25 * (1 - ring))
        a = np.clip(np.maximum(stone_m * 0.9, ring * 0.8) * cover, 0, 1)
        f = np.stack([fac, fac * 0.97, fac * 0.93], -1)
        return f, a, h
    if kind == 2:   # Felsplatte: flacher Fels mit Schichtlinien und Bruchkante
        m = blob(31, 0.06, 0.55)
        n = fbm(6, 4, 0.55, 32)
        strata = 0.5 + 0.5 * np.sin((yy * 14 + n * 3.0) * np.pi)
        h = (m * (0.6 + 0.4 * n) + 0.08 * strata * m) * 1.2
        crack = 1 - smooth(0.0, 0.008, voronoi_edges(9, 33))
        h -= crack * 0.25 * m
        tone = (0.8 + 0.15 * n - 0.25 * crack)[..., None]
        f = np.concatenate([tone, tone * 0.98, tone * 1.0], -1)
        return f, np.clip(m * 0.95, 0, 1), h * 1.5
    if kind == 3:   # Erdfleck: weiche dunkle, feuchte Erde
        m = blob(41, 0.4, 0.6) * (0.55 + 0.45 * fbm(5, 5, 0.6, 42))
        f = np.stack([0.62 + 0 * m, 0.55 + 0 * m, 0.48 + 0 * m], -1)
        return f, np.clip(m * 0.9, 0, 1), m * 0.08
    if kind == 4:   # Erosionsrinnen: Laengsrillen (entlang v = hangabwaerts)
        n = fbm(5, 3, 0.55, 51)
        warp = (n - 0.5) * 0.12
        stripes = np.abs(np.sin((xx + warp) * np.pi * 9))
        gully = 1 - smooth(0.0, 0.35, stripes)
        fade = smooth(0.0, 0.25, yy) * (1 - smooth(0.75, 1.0, yy)) * (1 - smooth(0.3, 0.5, np.abs(xx - 0.5)))
        a = gully * fade * (0.6 + 0.4 * fbm(4, 8, 0.5, 52))
        f = np.stack([0.55 + 0 * a, 0.5 + 0 * a, 0.46 + 0 * a], -1)
        return f, np.clip(a, 0, 1), -gully * fade * 0.5
    if kind == 5:   # Brandfleck: schwarzbraun, ausgefranster Rand
        m = blob(61, 0.25, 0.7)
        n = fbm(5, 6, 0.55, 62)
        f = np.stack([0.16 + 0.15 * n, 0.14 + 0.13 * n, 0.12 + 0.1 * n], -1)
        return f, np.clip(m * (0.75 + 0.25 * n), 0, 1), -m * 0.05
    if kind == 6:   # Sandwellen: vom Wind gezeichnete Rippel
        n = fbm(4, 3, 0.5, 71)
        ph = (yy + (n - 0.5) * 0.15) * np.pi * 22
        rip = 0.5 + 0.5 * np.sin(ph) ** 3
        m = blob(72, 0.4, 0.5)
        h = rip * m * 0.3
        f = np.stack([0.86 + 0.1 * rip, 0.84 + 0.1 * rip, 0.8 + 0.1 * rip], -1)
        return f, np.clip(m * 0.8, 0, 1), h
    # 7 Pflanzenfleck: trockenes Gestruepp als Sprenkel
    m = blob(81, 0.35, 0.6)
    spk = (np.random.default_rng(82).random((S, S)) > 0.86).astype(np.float32)
    spk = gaussian_filter(spk, 1.2) * 3.0
    a = np.clip(spk, 0, 1) * m
    f = np.stack([0.52 + 0 * a, 0.56 + 0 * a, 0.4 + 0 * a], -1)
    return f, np.clip(a * 0.85, 0, 1), spk * m * 0.15


def main():
    W, H = S * 4, S * 2
    col = np.ones((H, W, 4), np.float32)
    nm = np.zeros((H, W, 3), np.float32)
    nm[..., 2] = 1
    for k in range(8):
        f, a, h = cell(k)
        # Rand des Feldes immer leer (keine Ueberlaeufe beim Filtern)
        border = smooth(0.0, 0.02, np.minimum(np.minimum(xx, 1 - xx), np.minimum(yy, 1 - yy)))
        a = a * border
        ox, oy = (k % 4) * S, (k // 4) * S
        col[oy:oy + S, ox:ox + S, :3] = np.clip(f, 0, 1)
        col[oy:oy + S, ox:ox + S, 3] = a
        nm[oy:oy + S, ox:ox + S] = normal_from(gaussian_filter(h, 0.8), 18.0)
        print('Sorte', k, 'Deckung %.0f %%' % (100 * a.mean()))
    out = os.path.join(ROOT, 'data/base/modtex')
    Image.fromarray((col * 255).clip(0, 255).astype(np.uint8), 'RGBA').save(os.path.join(out, 'page-2923-moddecal.png'))
    Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8), 'RGB').save(os.path.join(out, 'page-2923-moddecal_nm.png'))


if __name__ == '__main__':
    main()
