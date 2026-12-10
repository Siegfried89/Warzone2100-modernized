#!/usr/bin/env python3
# Boden-Decals wie Supreme Commander (Collapse Protocol, 07.12.): 16 Sorten in einem Atlas 2048x2048 (4 x 4 Felder zu 512).
# Die Decals werden im Spiel MULTIPLIKATIV ueber den fertig beleuchteten Boden gelegt (moddecals.cpp, moddecal.frag):
#   page-2923-moddecal.png     RGB = Faktor auf die Bodenfarbe (1 = unveraendert, dunkler = Risse/Erde/Fels), A = Deckung
#   page-2923-moddecal_nm.png  Normalenkarte (Relief: im Spiel je nach Sonnenstand hell/dunkel)
# Schatten, Wolken und Tageslicht des Bodens bleiben so automatisch erhalten.
# Sorten: 0 Risse, 1 Geroell, 2 Felsplatte, 3 Erdfleck, 4 Erosionsrinnen, 5 Brandfleck, 6 Sandwellen, 7 Pflanzenfleck,
# (10.12., Wunsch 07.12. 17:47 "mehr und supreme commanderlike decals. Vor allem die unregelmaessigen Risse im Boden sind cool"):
# 8 langer Spalt (gezackt, mit Seitenaesten, wird laenglich gelegt), 9 verzweigter Riss (Baum aus einem Punkt), 10 feine Haarrisse
# (lange unregelmaessige Linien), 11 dunkler Fleck mit Rand, 12 Kiesel, 13 zersprungener Fels, 14 Flechten, 15 Risse im Meeresgrund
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
    if kind == 8:   # langer Spalt: laengs (u), gezackt, Seitenaeste; im Spiel 2,5-mal so lang wie breit gelegt
        r = np.random.default_rng(801)
        segs = crack_tree(r, 0.04, 0.5 + r.uniform(-0.05, 0.05), 0.0, 0.95, 0.012, 2, wander=0.22, branch=0.10, step=0.022)
        segs = [(x0, y0, x1, y1, w) for (x0, y0, x1, y1, w) in segs]
        fade = smooth(0.0, 0.08, xx) * (1 - smooth(0.92, 1.0, xx))
        return crack_cell(raster_cracks(segs), fade=fade)
    if kind == 9:   # verzweigter Riss aus einem Punkt (wie die Risse im SupCom-Boden)
        r = np.random.default_rng(901)
        segs = []
        for k in range(5):
            ang = k * 2 * np.pi / 5 + r.uniform(-0.4, 0.4)
            crack_tree(r, 0.5, 0.5, ang, r.uniform(0.30, 0.46), 0.013, 2, wander=0.24, branch=0.12, step=0.02, out=segs)
        return crack_cell(raster_cracks(segs), fade=blob(902, 0.3, 0.3))
    if kind == 10:  # feine Haarrisse: wenige lange, sehr unregelmaessige Linien
        r = np.random.default_rng(1001)
        segs = []
        for k in range(7):
            x0, y0 = r.uniform(0.15, 0.85), r.uniform(0.15, 0.85)
            crack_tree(r, x0, y0, r.uniform(0, 2 * np.pi), r.uniform(0.3, 0.6), 0.007, 1, wander=0.3, branch=0.1, step=0.018, out=segs)
        return crack_cell(raster_cracks(segs), rim_px=2.0, dark=0.5, rimdark=0.06, fade=blob(1002, 0.35, 0.4), depthk=0.6)
    if kind == 11:  # dunkler Fleck mit Rand (Oel, Feuchte)
        m = blob(1101, 0.25, 0.65)
        n = fbm(5, 5, 0.55, 1102)
        ringm = np.clip(1 - np.abs(m - 0.35) / 0.12, 0, 1)
        fac = 0.55 + 0.25 * n - 0.12 * ringm
        f = np.stack([fac, fac * 0.96, fac * 0.92], -1)
        return f, np.clip(m * 0.85, 0, 1), -m * 0.04 + ringm * 0.03
    if kind == 12:  # Kiesel: viele kleine runde Steine, locker gestreut
        h = np.zeros((S, S), np.float32)
        stone_m = np.zeros((S, S), np.float32)
        r = np.random.default_rng(1201)
        cover = blob(1202, 0.45, 0.6)
        for i in range(900):
            cx, cy = r.random(2)
            if cover[int(cy * (S - 1)), int(cx * (S - 1))] < r.random():
                continue
            rad = 0.004 + 0.010 * r.random() ** 1.5
            d = ((xx - cx) ** 2 + (yy - cy) ** 2) / (rad * rad)
            st = np.clip(1 - d, 0, 1)
            h = np.maximum(h, np.sqrt(st) * rad * 50)
            stone_m = np.maximum(stone_m, smooth(0.0, 0.3, st))
        tone = 0.85 + 0.15 * fbm(3, 30, 0.5, 1203)
        f = np.stack([tone, tone * 0.97, tone * 0.94], -1)
        return f, np.clip(stone_m * 0.9 * cover, 0, 1), h
    if kind == 13:  # zersprungener Fels: Platte mit tiefen, unregelmaessigen Spruengen
        m = blob(1301, 0.08, 0.5)
        r = np.random.default_rng(1302)
        segs = []
        for k in range(4):
            crack_tree(r, r.uniform(0.2, 0.8), r.uniform(0.2, 0.8), r.uniform(0, 2 * np.pi), r.uniform(0.35, 0.6), 0.012, 2, wander=0.25,
                       branch=0.14, step=0.02, out=segs)
        c = raster_cracks(segs)
        n = fbm(6, 4, 0.55, 1303)
        tone = 0.78 + 0.16 * n - 0.5 * c
        f = np.stack([tone, tone * 0.98, tone], -1)
        return f, np.clip(m * 0.92, 0, 1), (m * (0.55 + 0.4 * n) - c * 0.6) * 1.3
    if kind == 14:  # Flechten/Moos: gruen-graue Sprenkel in Flecken
        m = blob(1401, 0.35, 0.7)
        n = fbm(5, 10, 0.6, 1402)
        spots = smooth(0.48, 0.62, n) * m
        f = np.stack([0.62 + 0 * spots, 0.70 + 0 * spots, 0.55 + 0 * spots], -1)
        return f, np.clip(spots * 0.8, 0, 1), spots * 0.06
    if kind == 15:  # Risse im Meeresgrund: breite, weiche, verzweigte Linien (unter dem Flachwasser sichtbar)
        r = np.random.default_rng(1501)
        segs = []
        crack_tree(r, 0.02, r.uniform(0.35, 0.65), r.uniform(-0.2, 0.2), 1.0, 0.018, 2, wander=0.28, branch=0.16, step=0.02, out=segs)
        crack_tree(r, r.uniform(0.3, 0.7), 0.02, np.pi / 2 + r.uniform(-0.3, 0.3), 0.8, 0.013, 2, wander=0.28, branch=0.14, step=0.02, out=segs)
        return crack_cell(raster_cracks(segs), rim_px=5.0, dark=0.45, rimdark=0.12, fade=blob(1502, 0.25, 0.3), tint=(0.92, 0.97, 1.0))
    # 7 Pflanzenfleck: trockenes Gestruepp als Sprenkel
    m = blob(81, 0.35, 0.6)
    spk = (np.random.default_rng(82).random((S, S)) > 0.86).astype(np.float32)
    spk = gaussian_filter(spk, 1.2) * 3.0
    a = np.clip(spk, 0, 1) * m
    f = np.stack([0.52 + 0 * a, 0.56 + 0 * a, 0.4 + 0 * a], -1)
    return f, np.clip(a * 0.85, 0, 1), spk * m * 0.15


# ---------------------------------------------------------------------------------------------------------------------------------
# (10.12.) unregelmaessige Risse: Zufallslaeufe mit Zacken und Seitenaesten, mit abnehmender Breite, geglaettet gerastert
# ---------------------------------------------------------------------------------------------------------------------------------
from PIL import ImageDraw


def crack_tree(r, x, y, ang, length, width, depth, wander=0.45, branch=0.22, step=0.012, out=None):
    """Riss als Liste von Segmenten (x0, y0, x1, y1, Breite) in Feld-Koordinaten 0..1: gezackt (kurze gerade Stuecke mit Knicken),
    behaelt aber seine Hauptrichtung (Abweichung kehrt zurueck); duenne Seitenaeste, zur Spitze schmaler"""
    out = [] if out is None else out
    n = max(2, int(length / step))
    off = 0.0
    for i in range(n):
        off = off * 0.72 + r.normal(0, wander)
        if r.random() < 0.08:
            off += r.choice([-1, 1]) * r.uniform(0.4, 0.8)      # gelegentlicher harter Knick
        a = ang + off
        w = width * (1 - 0.8 * i / n)
        sl = step * r.uniform(0.6, 1.4)
        nx, ny = x + np.cos(a) * sl, y + np.sin(a) * sl
        out.append((x, y, nx, ny, w))
        if depth > 0 and r.random() < branch * (1 - 0.7 * i / n):
            side = 1 if r.random() < 0.5 else -1
            crack_tree(r, nx, ny, a + side * r.uniform(0.45, 1.0), length * r.uniform(0.15, 0.35), w * 0.55, depth - 1,
                       wander, branch * 0.6, step, out)
        x, y = nx, ny
    return out


def raster_cracks(segs, ss=2):
    N = S * ss
    img = Image.new('L', (N, N), 0)
    d = ImageDraw.Draw(img)
    for (x0, y0, x1, y1, w) in segs:
        wp = max(1.0, w * N)
        d.line([(x0 * N, y0 * N), (x1 * N, y1 * N)], fill=255, width=int(round(wp)))
        r = wp / 2
        d.ellipse([x1 * N - r, y1 * N - r, x1 * N + r, y1 * N + r], fill=255)
    a = np.asarray(img.resize((S, S), Image.LANCZOS)).astype(np.float32) / 255.0
    return np.clip(a, 0, 1)


def crack_cell(c, rim_px=3.0, dark=0.48, rimdark=0.08, fade=None, tint=(1.0, 0.97, 0.93), depthk=0.9):
    c = gaussian_filter(c, 0.6)
    rim = np.clip(gaussian_filter(c, rim_px) * 2.2 - c, 0, 1)
    fac = 1 - dark * c - rimdark * rim
    f = np.stack([fac * tint[0], fac * tint[1], fac * tint[2]], -1)
    a = np.clip(c * 1.1 + rim * 0.55, 0, 1)
    if fade is not None:
        a = a * fade
    h = -c * depthk + 0.12 * rim
    return f, a, h


def main():
    W, H = S * 4, S * 4
    col = np.ones((H, W, 4), np.float32)
    col[..., 3] = 0
    nm = np.zeros((H, W, 3), np.float32)
    nm[..., 2] = 1
    for k in range(16):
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
