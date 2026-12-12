#!/usr/bin/env python3
"""rubble_gen.py - kantige Geroellbrocken fuer Grabungen (modvoxel-Geroell, Auswurf am Lochrand von modburrow).

Gemini-Rat 2 (12.12. 00:20, Vorschlag zum Lochrand): "asymmetrische, unregelmaessige Polyeder, keine Ellipsoide; 6-12 flache
Bruchflaechen, scharfe Kanten, leichte Absplitterungen an den Ecken"; je Brocken +-15 % Helligkeit, obere Kanten heller, Unterseite
dunkler, einzelne roetlich/ocker (die Farbe je Brocken setzt modvoxel). Die bisherigen Brocken (boulders_gen.py) waren weiche
Kartoffeln.

Eigene Modelle: Schnitt aus Halbraeumen (konvexe Huelle zufaelliger Punkte + kleine Eckschnitte = Absplitterungen), unten eine flache
Auflage. Jede Bruchflaeche ist eben, harte Kanten (Normalen je Flaeche), eigene Abbildung je Flaeche (Ebenenprojektion, keine Dehnung).
Textur page-2995-modchunk (1024 x 1024): drei Baender aus dem Felsbild des Blockvolumens (voxrock_gen.py) - oben heller (Licht von oben,
obere Kanten), Seiten normal, Unterseite dunkel; Normalen- und Glanzkarte aus denselben Stellen.
  modchunk1..6.pie  Halbmesser ~20 (wie die frueheren Brocken im Mittel), verschiedene Formen: flach, hoch, splitterig, wuerfelig
  modrubble1..2.pie Abbau-Brocken (modrubble, Radlader): je drei kantige Bruchstuecke (ersetzt die weichen aus boulders_gen.py)
Aufruf: python3 tools/collapse/rubble_gen.py
"""
import math, os

import numpy as np
from PIL import Image
from scipy.spatial import ConvexHull, HalfspaceIntersection

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'data', 'base'))
PAGE = 'page-2995-modchunk'
SRC = 'page-2993-voxrock'
T = 1024
BAND = T // 3                 # drei Baender uebereinander: oben (hell), Seite, unten (dunkel)
TEX_UNITS = 58.0              # Modell-Einheiten je Bandhoehe


def page():
    d = os.path.join(ROOT, 'modtex')
    col = np.asarray(Image.open(os.path.join(d, SRC + '.png')).convert('RGB'), np.float32) / 255.0
    nm = np.asarray(Image.open(os.path.join(d, SRC + '_nm.png')).convert('RGB'), np.float32)
    sp = np.asarray(Image.open(os.path.join(d, SRC + '_spec.png')).convert('RGB'), np.float32)
    out_c = np.zeros((T, T, 3), np.float32)
    out_n = np.zeros((T, T, 3), np.float32)
    out_s = np.zeros((T, T, 3), np.float32)
    lum = col.mean(axis=2, keepdims=True)
    # (Gemini) oben ~20 % heller, unten ~35 % dunkler; frische Bruchflaechen etwas kraeftiger in der Farbe als der verwitterte Wall
    for b, (gain, sat, y0) in enumerate(((1.44, 1.06, 40), (1.2, 1.0, 380), (0.78, 0.92, 660))):
        src = col[y0:y0 + BAND]
        c = (lum[y0:y0 + BAND] + (src - lum[y0:y0 + BAND]) * sat) * gain
        out_c[b * BAND:(b + 1) * BAND] = c
        out_n[b * BAND:(b + 1) * BAND] = nm[y0:y0 + BAND]
        out_s[b * BAND:(b + 1) * BAND] = sp[y0:y0 + BAND] * (1.1 if b == 0 else 1.0)
    # Rest unter dem dritten Band (1024 - 3 * 341 = 1 Zeile)
    out_c[3 * BAND:] = out_c[3 * BAND - 1]
    out_n[3 * BAND:] = out_n[3 * BAND - 1]
    out_s[3 * BAND:] = out_s[3 * BAND - 1]
    Image.fromarray((np.clip(out_c, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + '.png'))
    Image.fromarray(np.clip(out_n, 0, 255).astype(np.uint8)).save(os.path.join(d, PAGE + '_nm.png'))
    Image.fromarray(np.clip(out_s, 0, 255).astype(np.uint8)).save(os.path.join(d, PAGE + '_spec.png'))


def chunk(seed, radius, stretch, npts, chips, flat):
    """konvexer Brocken als Schnitt von Halbraeumen; Rueckgabe: Liste ebener Flaechen (Normale, Eckpunkte im Umlauf)"""
    r = np.random.default_rng(seed)
    S = np.asarray(stretch) * radius
    # Bruchflaechen: npts Ebenen in gut verteilten, zufaellig verdrehten Richtungen, je Richtung unterschiedlich tief am Ellipsoid -
    # ergibt grosse, unregelmaessige Vielecke (Fuenf-, Sechsecke) statt Dreiecksfacetten
    k = np.arange(npts) + 0.5
    phi = np.arccos(1 - 2 * k / npts)
    th = math.pi * (1 + 5 ** 0.5) * k + r.uniform(0, 6.28)
    D = np.stack([np.cos(th) * np.sin(phi), np.cos(phi), np.sin(th) * np.sin(phi)], axis=1) + r.normal(scale=0.28, size=(npts, 3))
    D /= np.linalg.norm(D, axis=1, keepdims=True)
    planes = []
    for n in D:
        sup = math.sqrt(float(np.sum((S * n) ** 2)))
        planes.append(np.r_[n, -sup * r.uniform(0.72, 0.95)])
    hs0 = HalfspaceIntersection(np.array(planes), np.zeros(3))
    P = hs0.intersections
    hull = ConvexHull(P)
    # Absplitterungen: kleine Schnitte an den spitzesten Ecken
    verts = P[hull.vertices]
    far = verts[np.argsort(-np.linalg.norm(verts / S, axis=1))][:chips]
    for v in far:
        n = v / np.linalg.norm(v) + r.normal(scale=0.25, size=3)
        n /= np.linalg.norm(n)
        cut = np.dot(v, n) * r.uniform(0.84, 0.92)
        planes.append(np.r_[n, -cut])
    # flache Auflage unten
    bottom = -radius * stretch[1] * flat
    planes.append(np.array([0.0, -1.0, 0.0, bottom]))      # -y + bottom <= 0  ->  y >= bottom
    hs = HalfspaceIntersection(np.array(planes), np.zeros(3))
    Q = hs.intersections
    h2 = ConvexHull(Q)
    # Dreiecke zu ebenen Flaechen zusammenfassen (gleiche Ebene)
    faces = {}
    for simplex, eq in zip(h2.simplices, h2.equations):
        key = tuple(np.round(eq, 4))
        faces.setdefault(key, []).append(simplex)
    out = []
    for key, tris in faces.items():
        n = np.array(key[:3])
        idx = sorted(set(int(i) for t in tris for i in t))
        pts = Q[idx]
        c = pts.mean(axis=0)
        t = np.cross(n, [0.0, 1.0, 0.0]) if abs(n[1]) < 0.9 else np.cross(n, [1.0, 0.0, 0.0])
        t /= np.linalg.norm(t)
        b = np.cross(n, t)
        ang = np.arctan2((pts - c) @ b, (pts - c) @ t)
        ring = pts[np.argsort(ang)]                          # gegen den Uhrzeigersinn von aussen gesehen
        out.append((n, ring))
    # aufsetzen: Unterkante auf 0, etwas eingegraben
    ymin = min(rg[:, 1].min() for _, rg in out)
    return [(n, rg - np.array([0.0, ymin + radius * 0.06, 0.0])) for n, rg in out]


def write_pie(faces, name, seed):
    r = np.random.default_rng(seed)
    pts, nrms, polys = [], [], []
    sc = (BAND / T) / TEX_UNITS
    for n, ring in faces:
        band = 0 if n[1] > 0.45 else (2 if n[1] < -0.35 else 1)
        t = np.cross(n, [0.0, 1.0, 0.0]) if abs(n[1]) < 0.9 else np.cross(n, [1.0, 0.0, 0.0])
        t /= np.linalg.norm(t)
        b = np.cross(n, t)
        u = ring @ t
        v = ring @ b
        u = (u - u.min()) * sc
        v = (v - v.min()) * sc
        ou = r.uniform(0.01, max(0.011, 0.99 - u.max()))
        ov = band * BAND / T + r.uniform(0.004, max(0.0041, BAND / T - 0.004 - v.max()))
        base = len(pts)
        for k, p in enumerate(ring):
            pts.append(p)
        uv = [(ou + u[k], ov + v[k]) for k in range(len(ring))]
        for k in range(1, len(ring) - 1):                    # Faecher (eben und konvex)
            polys.append((base, base + k, base + k + 1, (uv[0], uv[k], uv[k + 1])))
            nrms.append(n)
    L = ['PIE 3', 'TYPE 200', 'TEXTURE 0 %s.png 0 0' % PAGE, 'NORMALMAP 0 %s_nm.png' % PAGE, 'SPECULARMAP 0 %s_spec.png' % PAGE,
         'LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(pts)]
    L += ['\t%.2f %.2f %.2f' % tuple(p) for p in pts]
    L.append('NORMALS %d' % len(polys))
    L += ['\t' + ' '.join('%.4f %.4f %.4f' % tuple(n) for _ in range(3)) for n in nrms]
    L.append('POLYGONS %d' % len(polys))
    L += ['\t200 3 %d %d %d ' % (a, bb, c) + ' '.join('%.5f %.5f' % uv for uv in uvs) for (a, bb, c, uvs) in polys]
    open(os.path.join(ROOT, 'features', name), 'w').write('\n'.join(L) + '\n')
    print(name, 'Flaechen', len(faces), 'Punkte', len(pts), 'Dreiecke', len(polys))


# (Halbmesser, Streckung x/y/z, Punkte, Absplitterungen, Auflage) - verschiedene Bruchformen
SHAPES = [
    (20, (1.15, 0.75, 0.95), 11, 3, 0.55),   # breiter Brocken
    (20, (0.9, 1.05, 0.85), 10, 2, 0.6),     # hoeher, wuerfelig
    (21, (1.35, 0.55, 0.9), 12, 3, 0.5),     # flache Platte (Schicht abgeplatzt)
    (19, (1.25, 0.8, 0.7), 9, 4, 0.55),      # splitterig, lang
    (20, (1.0, 0.85, 1.0), 13, 3, 0.6),      # rundlich-kantig
    (22, (1.2, 0.7, 1.1), 8, 2, 0.5),        # grob, wenige grosse Flaechen
]

def cluster(i):
    """Abbau-Brocken fuer modrubble (Radlader raeumen sie weg): drei kantige Bruchstuecke beieinander (vorher weiche Kugeln)"""
    faces = []
    for k, (rad, off) in enumerate(((16 + 4 * i, (0, 0, 0)), (8, (18, 0, 10)), (6, (-14, 0, -12)))):
        st = SHAPES[(i * 3 + k) % len(SHAPES)][1]
        f = chunk(29970 + 10 * i + k, rad, st, 9 + k, 2, 0.55)
        faces += [(n, rg + np.asarray(off, float)) for n, rg in f]
    return faces


if __name__ == '__main__':
    page()
    for i, (rad, st, npts, chips, flat) in enumerate(SHAPES, 1):
        write_pie(chunk(29950 + i, rad, st, npts, chips, flat), 'modchunk%d.pie' % i, 29960 + i)
    for i in (1, 2):
        write_pie(cluster(i), 'modrubble%d.pie' % i, 29990 + i)
