#!/usr/bin/env python3
"""asteroids_gen.py - frei schwebende Asteroiden fuer den Hochorbit (Engine modspacemap: Asteroidenfelder in mittlerer Entfernung).

Nutzer 11.12. 19:02: "Außerdem wieder mehr Nebulae, schönere, Asteroiden und ganze Asteroidenfelder wandern in mittleren Entfernungen
herum..." - eigene Modelle: unregelmaessige Koerper (Ikosaeder-Kugel, 3x unterteilt), grob verformt (Kartoffel- bis Splitterform),
Einschlagkrater mit Wall, einzelne Bruchflaechen; weiche Normalen. Textur page-2996-modasteroid: grau-braunes Regolith aus dem Felsbild des
Blockvolumens (voxrock_gen.py), entsaettigt, mit hellen Staubflecken und dunklen Kratern; Normalen- und Glanzkarte dazu.
  modasteroid1..4.pie  Halbmesser ~100 (die Engine skaliert)
Aufruf: python3 tools/collapse/asteroids_gen.py
"""
import math, os

import numpy as np
from PIL import Image

import boulders_gen as bg

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'data', 'base'))
PAGE = 'page-2996-modasteroid'
SRC = 'page-2993-voxrock'


def page():
    d = os.path.join(ROOT, 'modtex')
    col = np.asarray(Image.open(os.path.join(d, SRC + '.png')).convert('RGB'), np.float32) / 255.0
    lum = col.mean(axis=2, keepdims=True)
    grey = lum + (col - lum) * 0.35                       # fast grau, ein Hauch Braun
    n = bg.periodic_noise(1024, 9, 7)[..., None]
    dust = bg.periodic_noise(1024, 3, 8)[..., None]
    c = grey * (0.9 + 0.35 * n) + np.array([0.06, 0.055, 0.05]) * np.clip((dust - 0.5) * 3, 0, 1)
    c = np.clip(c * 1.85, 0, 1)
    Image.fromarray((c * 255).astype(np.uint8)).save(os.path.join(d, PAGE + '.png'))
    nm = Image.open(os.path.join(d, SRC + '_nm.png')).convert('RGB')
    nm.save(os.path.join(d, PAGE + '_nm.png'))
    sp = np.asarray(Image.open(os.path.join(d, SRC + '_spec.png')).convert('L'), np.float32) * 0.5
    Image.fromarray(sp.astype(np.uint8)).convert('RGB').save(os.path.join(d, PAGE + '_spec.png'))


def asteroid(seed, stretch, craters, cuts):
    V, F = bg.icosphere(3)
    r = np.random.default_rng(seed)
    disp = np.array([bg.vnoise3(v * 1.3, seed) for v in V]) / 1.6
    fine = np.array([bg.vnoise3(v * 4.0, seed + 1) for v in V]) / 1.6
    P = V * (1 + 0.26 * disp + 0.05 * fine)[:, None] * np.asarray(stretch) * 100.0
    # Einschlagkrater: Schuessel mit Wall
    for _ in range(craters):
        c = r.normal(size=3); c /= np.linalg.norm(c)
        rad = r.uniform(0.18, 0.45)
        depth = r.uniform(0.12, 0.22) * 100.0
        ang = np.arccos(np.clip(V @ c, -1, 1))
        t = ang / rad
        bowl = np.where(t < 1, -(1 - t * t), 0) * depth
        rim = np.exp(-((t - 1.05) / 0.18) ** 2) * depth * 0.35
        P += V * (bowl + rim)[:, None]
    # Bruchflaechen (Abplatzungen)
    for _ in range(cuts):
        d = r.normal(size=3); d /= np.linalg.norm(d)
        h = P @ d
        cut = np.quantile(h, r.uniform(0.82, 0.92))
        P -= np.outer(np.maximum(h - cut, 0) * 0.9, d)
    N = np.zeros_like(P)
    for a, b, c in F:
        n = np.cross(P[b] - P[a], P[c] - P[a])
        N[a] += n; N[b] += n; N[c] += n
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    m = bg.Mesh()
    m.P = [tuple(p) for p in P]
    m.N = [tuple(n) for n in N]
    for a, b, c in F:
        pa, pb, pc = P[a], P[b], P[c]
        n = np.cross(pb - pa, pc - pa)
        ax = int(np.argmax(np.abs(n)))
        idx = [i for i in range(3) if i != ax]
        uvs = [(p[idx[0]], p[idx[1]]) for p in (pa, pb, pc)]
        m.F.append((a, b, c, (uvs[0], uvs[1], uvs[2])))
    return m


def write_pie(m, name):
    allc = [c for (_, _, _, uvs) in m.F for uv in uvs for c in uv]
    lo, hi = min(allc), max(allc)
    sc = 0.98 / max(hi - lo, 60.0)
    m.F = [(a, b, c, tuple(((uv[0] - lo) * sc + 0.01, (uv[1] - lo) * sc + 0.01) for uv in uvs)) for (a, b, c, uvs) in m.F]
    L = ['PIE 3', 'TYPE 200', 'TEXTURE 0 %s.png 0 0' % PAGE, 'NORMALMAP 0 %s_nm.png' % PAGE, 'SPECULARMAP 0 %s_spec.png' % PAGE,
         'LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(m.P)]
    L += ['\t%.2f %.2f %.2f' % p for p in m.P]
    L.append('NORMALS %d' % len(m.F))
    L += ['\t' + ' '.join('%.4f %.4f %.4f' % m.N[i] for i in (a, b, c)) for (a, b, c, _) in m.F]
    L.append('POLYGONS %d' % len(m.F))
    L += ['\t200 3 %d %d %d ' % (a, b, c) + ' '.join('%.5f %.5f' % uv for uv in uvs) for (a, b, c, uvs) in m.F]
    open(os.path.join(ROOT, 'features', name), 'w').write('\n'.join(L) + '\n')
    print(name, 'Punkte', len(m.P), 'Dreiecke', len(m.F))


SHAPES = [((1.2, 0.85, 0.95), 6, 2), ((1.5, 0.7, 0.8), 4, 3), ((0.95, 0.9, 1.0), 8, 1), ((1.3, 1.0, 0.65), 5, 4)]

if __name__ == '__main__':
    page()
    for i, (st, cr, cu) in enumerate(SHAPES, 1):
        write_pie(asteroid(29960 + i, st, cr, cu), 'modasteroid%d.pie' % i)
