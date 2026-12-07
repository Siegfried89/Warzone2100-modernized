#!/usr/bin/env python3
# Prototyp (Collapse Protocol, 07.12.): Normalen-, Glanz- und Verschattungskarte aus einer WZ-Texturseite ableiten.
# Gleiches Verfahren wie im Spiel (lib/ivis_opengl/modpagemaps.cpp) - hier nur zum Abstimmen der Werte.
# Aufruf: pagemaps_gen.py <seite.png> <ausgabeordner>
#   <ordner>/<seite>.png        Farbe mit eingebackener Verschattung (Fugen/Ecken dunkler)
#   <ordner>/<seite>_nm.png     Normalenkarte (Tangentenraum, aus der Helligkeit: hell = erhaben)
#   <ordner>/<seite>_glint.png  Glanzkarte: Metall glaenzt, Kanten blitzen in Flecken ueber 0,75, Gummi/dunkel matt
import os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def process(src, outdir):
    im = Image.open(src).convert('RGBA')
    a = np.asarray(im).astype(np.float32) / 255.0
    rgb, alpha = a[..., :3], a[..., 3]
    lum = rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    mx, mn = rgb.max(-1), rgb.min(-1)
    sat = np.where(mx > 1e-3, (mx - mn) / np.maximum(mx, 1e-3), 0)
    # leere Flaechen der Seite (durchsichtig oder fast schwarz) bekommen keine Kanten
    solid = (alpha > 0.5) & (mx > 0.03)
    w = gaussian_filter(solid.astype(np.float32), 2.0) + 1e-4
    lum_f = gaussian_filter(lum * solid, 2.0) / w
    lum_s = np.where(solid, lum, lum_f)
    # Hoehe: hell = erhaben, zwei Massstaebe (feine Nieten/Fugen + groessere Platten)
    h = 0.65 * gaussian_filter(lum_s, 0.8) + 0.35 * gaussian_filter(lum_s, 3.0)
    # Normalenkarte
    k = 4.5
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * k
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * k
    n = np.stack([-gx, gy, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    n[~solid] = (0, 0, 1)
    nm = ((n * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)
    # Verschattung: Vertiefungen (tiefer als die Umgebung) dunkler
    cav = gaussian_filter(h, 4.0) - h
    ao = np.clip(1.0 - 2.6 * np.maximum(cav, 0), 0.5, 1.0)
    ao = np.where(solid, ao, 1.0)
    col = rgb * (1.0 - 0.75 * (1.0 - ao))[..., None]
    # Glanz: Materialien aus der Farbe
    metal = smoothstep(0.22, 0.5, lum) * (1 - smoothstep(0.12, 0.38, sat))
    rubber = 1 - smoothstep(0.07, 0.18, lum)
    paint = smoothstep(0.25, 0.5, sat) * smoothstep(0.15, 0.35, lum)
    base = 0.14 + 0.36 * metal + 0.16 * paint - 0.1 * rubber
    # Blitzer: erhabene Kanten auf Metall, nur in Flecken (nicht ueberall) - darueber 0,75 = scharfer Sonnenreflex
    ridge = np.maximum(h - gaussian_filter(h, 1.5), 0)
    rng = np.random.default_rng(7)
    patch = gaussian_filter(rng.standard_normal(h.shape).astype(np.float32), 9.0)
    patch = smoothstep(0.15, 0.55, patch / (patch.std() + 1e-6) * 0.5 + 0.5)
    glint = np.clip(ridge * 22.0, 0, 1) * metal * patch
    spec = np.clip(base + 0.55 * glint, 0.0, 1.0) * ao
    spec = np.where(solid, spec, 0.0)
    name = os.path.splitext(os.path.basename(src))[0]
    os.makedirs(outdir, exist_ok=True)
    Image.fromarray(np.dstack([(col * 255).clip(0, 255).astype(np.uint8), (alpha * 255).astype(np.uint8)]), 'RGBA').save(os.path.join(outdir, name + '.png'))
    Image.fromarray(nm, 'RGB').save(os.path.join(outdir, name + '_nm.png'))
    s8 = (spec * 255).clip(0, 255).astype(np.uint8)
    Image.fromarray(np.dstack([s8, s8, s8]), 'RGB').save(os.path.join(outdir, name + '_glint.png'))
    print(name, 'Glanz >0.75: %.1f %%' % (100.0 * (spec > 0.75).mean()), 'Metall %.0f %%' % (100 * metal.mean()))


if __name__ == '__main__':
    for p in sys.argv[1:-1]:
        process(p, sys.argv[-1])
