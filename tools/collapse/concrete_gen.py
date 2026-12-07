#!/usr/bin/env python3
# AAA-Betonboden unter Gebaeuden (Collapse Protocol, Plan Punkt 11 "Texturen AAA - Beton-Pixelraender ersetzen"): ersetzt die alten
# 128er Betonkacheln (aus der verrauschten WZ-Kachel 22 hochgerechnet - wirkten pixelig) durch eigene, glatte 256er Kacheln mit
# Normalen- und Glanzkarte. Gleiche 47 Formen wie concretetiles.py (voller Beton + 46 Randformen, Reihenfolge ueber canonical()).
#  - Beton: 2 x 2 Platten je Feld mit Dehnfugen genau am Feldrand und in der Mitte (Felder duerfen gedreht werden), je Platte eigener
#    Farbton, grosse weiche Flecken, feiner Zuschlag (weiche Koernung, kein Pixelrauschen), Glaettspuren, Haarrisse, Oelflecken,
#    abgeplatzte Fugenkanten. Alles periodisch in der Feldgroesse - benachbarte Felder schliessen nahtlos an.
#  - Rand (15:38): klare, wild ausgefranste Bruchkante mit Brocken, dunklem Bruchrand und Staub (nicht mehr weich auslaufend).
# Ausgabe: data/base/modtex/concrete/tile-<i>.png (klassisch), tile-<i>-hq.png (Remastered-Helligkeit), tile-0_nm.png, tile-0_sm.png
# (Nutzer 07.12. 13:55 "zwei Versionen"): concrete/ = grosse Platten fuer die klobigen Projekt-/Fraktionsgebaeude,
# concrete_s/ = kleine Platten (8 x 8 je Feld wie die alte WZ-Kachel 22) mit deren bunten Details fuer die kleinen Scav-Gebaeude
import math, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data', 'base', 'modtex', 'concrete')
S = 256
FADE = 0.22
HQ_GAIN = 0.48          # Remastered-Kacheln sind im Mittel gut halb so hell wie die klassischen (siehe concretetiles.py)

yy, xx = np.mgrid[0:S, 0:S].astype(float)
U = (xx + 0.5) / S
V = (yy + 0.5) / S


def pnoise(freq, seed, oct=4, gain=0.5):
    """periodisches Wertrauschen (Periode = ein Feld), bikubisch geglaettet, Summe mehrerer Oktaven -> -0.5..0.5"""
    rng = np.random.default_rng(seed)
    out = np.zeros((S, S)); amp = 1.0; tot = 0.0
    f = freq
    for _ in range(oct):
        g = rng.random((f, f))
        g = np.tile(g, (3, 3))
        z = ndimage.zoom(g, S / f, order=3, mode='grid-wrap', grid_mode=True)
        o = z.shape[0] // 3
        out += amp * (z[o:o + S, o:o + S] - 0.5)
        tot += amp; amp *= gain; f *= 2
    return out / tot


def canonical(m):
    e = m & 15
    c = 0
    if (m & 16) and not (e & (1 | 2)): c |= 16
    if (m & 32) and not (e & (4 | 2)): c |= 32
    if (m & 64) and not (e & (4 | 8)): c |= 64
    if (m & 128) and not (e & (1 | 8)): c |= 128
    return e | c


# ------------------------------------------------------------------------------------------------------------------------------
# voller Beton
# ------------------------------------------------------------------------------------------------------------------------------
def concrete():
    # Platten 2 x 2: Abstand zur naechsten Fuge (Feldrand und Mitte), in Pixeln
    gx = np.minimum(np.abs(((U * 2) % 1.0) - 0.0), np.abs(((U * 2) % 1.0) - 1.0)) * S / 2
    gy = np.minimum(np.abs(((V * 2) % 1.0) - 0.0), np.abs(((V * 2) % 1.0) - 1.0)) * S / 2
    jd = np.minimum(gx, gy)                                   # Abstand zur Fuge
    slab = (np.floor(U * 2) + 2 * np.floor(V * 2)).astype(int)
    tone = np.array([0.0, 0.05, -0.04, 0.025])[slab]         # je Platte ein wenig anders

    big = pnoise(3, 11, 4)                                    # grosse Flecken
    mid = pnoise(12, 12, 3)
    fine = pnoise(48, 13, 2, 0.6)                             # Zuschlag (weich)
    trowel = pnoise(4, 14, 3) * 0.5 + 0.5
    brush = np.sin((U * 0.6 + V * 0.25) * S * 0.9 + pnoise(6, 15, 2) * 18) * 0.5   # feine Glaettspuren

    # Zuschlagkoerner: weiche helle/dunkle Punkte
    rng = np.random.default_rng(16)
    grains = np.zeros((S, S))
    for _ in range(900):
        cx, cy = rng.random() * S, rng.random() * S
        r = 0.7 + rng.random() * 1.3
        sgn = 1.0 if rng.random() < 0.55 else -0.8
        x0, x1 = int(cx - 4), int(cx + 5); y0, y1 = int(cy - 4), int(cy + 5)
        for yv in range(y0, y1):
            for xv in range(x0, x1):
                d = math.hypot(xv + 0.5 - cx, yv + 0.5 - cy)
                if d < r * 2.2:
                    grains[yv % S, xv % S] += sgn * max(0.0, 1 - d / (r * 2.2)) ** 2
    grains = np.clip(grains, -1, 1)

    # Haarrisse: wenige, duenne, leicht geschlaengelte Linien innerhalb der Platten
    cracks = np.zeros((S, S))
    rng = np.random.default_rng(17)
    for _ in range(4):
        x, y = rng.random() * S, rng.random() * S
        a = rng.random() * math.pi * 2
        for step in range(int(25 + rng.random() * 45)):
            a += (rng.random() - 0.5) * 0.5
            x += math.cos(a); y += math.sin(a)
            ix, iy = int(x) % S, int(y) % S
            cracks[iy, ix] = 1.0
    cracks = np.clip(ndimage.gaussian_filter(cracks, 0.5) * 1.6, 0, 1)
    cracks *= (jd > 3)

    # Oelflecken: weich, dunkel, glaenzend
    oil = np.zeros((S, S))
    rng = np.random.default_rng(18)
    for _ in range(3):
        cx, cy, r = rng.random(), rng.random(), 0.05 + rng.random() * 0.07
        du = np.minimum(np.abs(U - cx), 1 - np.abs(U - cx)); dv = np.minimum(np.abs(V - cy), 1 - np.abs(V - cy))
        d = np.hypot(du, dv * (0.7 + rng.random() * 0.6)) / r + pnoise(10, 30 + _, 2) * 0.8
        oil = np.maximum(oil, np.clip(1 - d, 0, 1) ** 1.5)

    # Fuge: Rinne mit dunkler Vergussmasse, Kanten leicht abgeplatzt (hell)
    groove = np.clip(1 - jd / 2.3, 0, 1)                        # 0..1 in der Fuge
    lip = np.clip(1 - np.abs(jd - 3.2) / 1.3, 0, 1) * np.clip(pnoise(40, 19, 2) * 3 + 0.4, 0, 1)

    base = 150.0 + 20 * big + 12 * mid + 7 * fine + 8 * grains + 3 * brush
    base *= (1 + tone)
    base *= (0.93 + 0.07 * trowel)
    col = np.stack([base * 0.985, base * 1.0, base * 1.025], -1)      # kuehles Grau
    stain = np.clip(big * 2.0 + 0.2, 0, 1) * 0.18                  # Wasserraender / Staub (leicht braeunlich)
    col = col * (1 - stain[..., None]) + np.array([128.0, 118.0, 104.0]) * stain[..., None]
    col = col * (1 - 0.55 * oil[..., None]) + np.array([40.0, 38.0, 36.0]) * (0.55 * oil[..., None])
    col = col * (1 - 0.2 * cracks[..., None])
    col = col * (1 - 0.62 * groove[..., None]) + np.array([46.0, 46.0, 48.0]) * (0.62 * groove[..., None])
    col = col + 18 * lip[..., None]

    height = 0.25 * fine + 0.35 * grains * 0.25 - 1.0 * groove - 0.35 * cracks + 0.15 * lip + 0.08 * big
    spec = 34 + 10 * fine + 70 * oil + 20 * groove - 8 * stain * 5 + 6 * grains
    return col, height, spec


def pavers(n=8):
    """(Nutzer 07.12. 13:55) Scav-Fassung: kleine quadratische Platten wie die alte WZ-Kachel 22 (8 x 8 je Feld) mit deren Details -
    je Platte eigener Ton, gefaste Kanten, Schmutz in den Fugen, bunte weiche Flecken (Rost, Ziegelstaub, Moos), ein paar gesprungene
    oder fehlende Ecken, Oelflecken. Weich und scharf statt Pixelrauschen."""
    rng = np.random.default_rng(77)
    cu, cv = U * n, V * n
    ix, iy = np.floor(cu).astype(int) % n, np.floor(cv).astype(int) % n
    fx, fy = cu - np.floor(cu), cv - np.floor(cv)
    px = S / n                                          # Pixel je Platte
    jd = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy)) * px     # Abstand zur Fuge in Pixeln
    tones = rng.normal(0.0, 0.075, (n, n))
    tone = tones[iy, ix]
    tilt_x = rng.normal(0.0, 0.25, (n, n))[iy, ix]; tilt_y = rng.normal(0.0, 0.25, (n, n))[iy, ix]   # leicht schiefe Platten

    big = pnoise(3, 61, 4)
    mid = pnoise(16, 62, 3)
    fine = pnoise(64, 63, 2, 0.6)
    groove = np.clip(1 - (jd - 0.4) / 1.4, 0, 1)        # Fuge
    bevel = np.clip(1 - np.abs(jd - 2.2) / 1.2, 0, 1) * (jd > 1.2)
    chip = np.clip((pnoise(24, 64, 2) - 0.25) * 6, 0, 1) * np.clip(1 - jd / 4.0, 0, 1)   # abgeplatzte Kanten

    base = 128.0 + 14 * big + 9 * mid + 7 * fine
    base *= (1 + tone)
    col = np.stack([base * 1.0, base * 0.985, base * 0.965], -1)
    # bunte weiche Flecken wie die alte Kachel: Rost/Ziegel (rotbraun, orange), Moos (oliv), etwas Violett
    palette = [np.array([160.0, 78, 48]), np.array([190.0, 118, 58]), np.array([102.0, 112, 62]), np.array([128.0, 94, 122]), np.array([66.0, 56, 46]), np.array([186.0, 176, 160]), np.array([140.0, 60, 58])]
    specks = np.zeros((S, S, 3)); sw = np.zeros((S, S))
    for k in range(950):
        cx, cy = rng.random() * S, rng.random() * S
        r = 0.6 + rng.random() * 2.2
        c = palette[rng.integers(0, len(palette))]
        a = 0.4 + rng.random() * 0.55
        x0, x1 = int(cx - 8), int(cx + 9); y0, y1 = int(cy - 8), int(cy + 9)
        yy_, xx_ = np.mgrid[y0:y1, x0:x1]
        d = np.hypot(xx_ + 0.5 - cx, yy_ + 0.5 - cy) / (r * 2.0)
        w = np.clip(1 - d, 0, 1) ** 1.6 * a
        specks[yy_ % S, xx_ % S] += w[..., None] * c
        sw[yy_ % S, xx_ % S] += w
    sw = np.clip(sw, 0, 1)
    specks = specks / np.maximum(sw[..., None], 1e-4)
    col = col * (1 - sw[..., None] * 0.85) + specks * (sw[..., None] * 0.85)
    col = col * (1 + 0.06 * pnoise(32, 66, 2)[..., None])   # Koernung je Platte
    # Schmutz sammelt sich in den Fugen und in grossen Flecken
    dirt = np.clip(big * 2.2 + 0.1, 0, 1) * 0.22
    col = col * (1 - dirt[..., None]) + np.array([96.0, 84.0, 70.0]) * dirt[..., None]
    # Oelflecken (wenige, weich)
    oil = np.zeros((S, S))
    for k in range(2):
        cx, cy, r = rng.random(), rng.random(), 0.06 + rng.random() * 0.05
        du = np.minimum(np.abs(U - cx), 1 - np.abs(U - cx)); dv = np.minimum(np.abs(V - cy), 1 - np.abs(V - cy))
        oil = np.maximum(oil, np.clip(1 - np.hypot(du, dv) / r - pnoise(12, 70 + k, 2), 0, 1) ** 1.5)
    col = col * (1 - 0.5 * oil[..., None]) + np.array([42.0, 40.0, 38.0]) * (0.5 * oil[..., None])
    # gesprungene Platten: ein Riss quer durch einzelne Platten
    cracks = np.zeros((S, S))
    for k in range(6):
        tx, ty = rng.integers(0, n), rng.integers(0, n)
        a = rng.random() * math.pi
        x, y = (tx + 0.2 + 0.6 * rng.random()) * px, (ty + 0.2 + 0.6 * rng.random()) * px
        for step in range(int(px * 1.2)):
            a += (rng.random() - 0.5) * 0.4
            x += math.cos(a); y += math.sin(a)
            if int(x // px) != tx or int(y // px) != ty: break
            cracks[int(y) % S, int(x) % S] = 1.0
    cracks = np.clip(ndimage.gaussian_filter(cracks, 0.5) * 1.6, 0, 1)
    col = col * (1 - 0.25 * cracks[..., None])
    col = col * (1 - 0.6 * groove[..., None]) + np.array([58.0, 54.0, 50.0]) * (0.6 * groove[..., None])
    col = col * (1 - 0.25 * chip[..., None]) + 10 * bevel[..., None]

    height = 0.25 * fine - 1.0 * groove + 0.25 * bevel * 0 - 0.4 * chip - 0.3 * cracks + (fx - 0.5) * tilt_x * 0.4 + (fy - 0.5) * tilt_y * 0.4 + 0.15 * sw
    spec = 30 + 10 * fine + 60 * oil + 15 * groove + 25 * bevel - 10 * sw
    return col, height, spec


def normals(height, scale):
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.5 * scale
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.5 * scale
    n = np.stack([-gx, gy, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return ((n * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)


# ------------------------------------------------------------------------------------------------------------------------------
# Randformen
# ------------------------------------------------------------------------------------------------------------------------------
EDGE_N = [pnoise(4, 40 + k, 4) for k in range(8)]   # periodisch -> laeuft an Feldraendern nahtlos weiter
# (Nutzer 07.12. 15:38 ueber die alten Pixel-Raender: "nicht so verschwommen und fast unsichtbar. sie haben sich wunderbar in wildem hin und
# her mit dem umliegenden Wuestenboden eingefuegt"): klare, ausgefranste Bruchkante statt weichem Auslaufen - grosse Buchten und Zungen
# (grobes Rauschen), dazu feines Zickzack (feines Rauschen), abgebrochene Brocken knapp vor der Kante und ein dunkler Bruchrand mit Staub
EDGE_H = [pnoise(24, 60 + k, 2) for k in range(8)]
CHUNK = pnoise(36, 77, 2)
EDGE_W = 0.17


def edge_cov(d, k):
    """> 0 = Beton (Abstand zur Kante in Feldbruchteilen)"""
    return EDGE_W - (d + EDGE_N[k] * 0.30 + EDGE_H[k] * 0.07)


def tile_alpha(m):
    """-> Deckung (scharfe Kante, 1,6 Bildpunkte Kantenglaettung), Bruchrand 0..1"""
    c = np.full((S, S), -1.0)
    if m & 1: c = np.maximum(c, edge_cov(V, 0))
    if m & 2: c = np.maximum(c, edge_cov(1 - U, 1))
    if m & 4: c = np.maximum(c, edge_cov(1 - V, 2))
    if m & 8: c = np.maximum(c, edge_cov(U, 3))
    if m & 16: c = np.maximum(c, edge_cov(np.hypot(1 - U, V), 4))
    if m & 32: c = np.maximum(c, edge_cov(np.hypot(1 - U, 1 - V), 5))
    if m & 64: c = np.maximum(c, edge_cov(np.hypot(U, 1 - V), 6))
    if m & 128: c = np.maximum(c, edge_cov(np.hypot(U, V), 7))
    a = np.clip(c * S / 1.6 + 0.5, 0, 1)
    chunk = np.clip((CHUNK - 0.27) * 40.0, 0, 1) * ((c > -0.07) & (c <= 0.004))
    a = np.maximum(a, chunk)
    rim = np.clip(1.0 - np.maximum(c, 0) * S / 6.0, 0, 1) * (a > 0)
    rim = np.maximum(rim, chunk * 0.6)
    return a, rim


def main():
    write_set(OUT, *concrete())
    write_set(os.path.join(ROOT, 'data', 'base', 'modtex', 'concrete_s'), *pavers())


def write_set(OUT, col, height, spec):
    os.makedirs(OUT, exist_ok=True)
    nm = normals(height, 3.0)
    dirt = pnoise(9, 50, 3)
    shapes = [None] + [m for m in range(1, 256) if canonical(m) == m]
    assert len(shapes) == 47
    for i, m in enumerate(shapes):
        if m is None:
            a = np.ones((S, S))
            c = col.copy()
        else:
            a, rim = tile_alpha(m)
            # Bruchrand: dunkler (abgebrochene, verschattete Kante), Staub und Erde vom Wuestenboden
            soil = np.clip(rim * 0.8 + dirt * 0.5 - 0.1, 0, 1) * 0.42
            c = col * (1 - 0.28 * rim[..., None])
            c = c * (1 - soil[..., None]) + np.array([112.0, 96.0, 78.0]) * soil[..., None]
        rgba = np.dstack([c, a * 255.0]).clip(0, 255).astype(np.uint8)
        hq = np.dstack([c * HQ_GAIN, a * 255.0]).clip(0, 255).astype(np.uint8)
        Image.fromarray(rgba, 'RGBA').save(os.path.join(OUT, 'tile-%d.png' % i), optimize=True)
        Image.fromarray(hq, 'RGBA').save(os.path.join(OUT, 'tile-%d-hq.png' % i), optimize=True)
        if i == 0:
            Image.fromarray(nm).save(os.path.join(OUT, 'tile-0_nm.png'), optimize=True)
            Image.fromarray(spec.clip(0, 255).astype(np.uint8)).save(os.path.join(OUT, 'tile-0_sm.png'), optimize=True)
    print('Betonkacheln:', len(shapes), 'nach', OUT)


if __name__ == '__main__':
    main()
