#!/usr/bin/env python3
"""anim_preview.py - Schnellansicht fuer PIE-Modelle mit mehreren Ebenen und ANIMOBJECT (Skelett-Animation wie in der Engine:
je Ebene M = T(Lage) * Rx(Neigung) * Ry(Richtung) * Rz(Rollen)). Software-Raster wie rr_preview.py.
Aufruf: anim_preview.py <modell.pie> <ausgabe.png> [Bild] [Gier] [Neigung] [Breite] [Hoehe] [Massstab]"""
import math
import os
import sys

import numpy as np
from PIL import Image


def load(path):
    L = open(path).read().split('\n')
    levels, tex, cur = [], None, None
    i = 0
    while i < len(L):
        s = L[i].strip()
        if s.startswith('TEXTURE'):
            tex = s.split()[2]
        elif s.startswith('LEVEL ') and not s.startswith('LEVELS'):
            cur = {'pts': None, 'polys': [], 'frames': []}
            levels.append(cur)
        elif s.startswith('POINTS'):
            n = int(s.split()[1]); cur['pts'] = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)]); i += n
        elif s.startswith('POLYGONS'):
            n = int(s.split()[1])
            for k in range(n):
                f = L[i + 1 + k].split()
                cnt = int(f[1]); ids = list(map(int, f[2:2 + cnt]))
                o = 2 + cnt + (4 if int(f[0], 16) & 0x4000 else 0)
                uv = list(map(float, f[o:o + 2 * cnt]))
                cur['polys'].append((ids, [(uv[2 * j], uv[2 * j + 1]) for j in range(cnt)]))
            i += n
        elif s.startswith('ANIMOBJECT'):
            n = int(s.split()[3])
            for k in range(n):
                f = L[i + 1 + k].split()
                cur['frames'].append([float(x) for x in f[1:10]])
            i += n
        i += 1
    return levels, tex


def Rx(a):
    c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def Ry(a):
    c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def Rz(a):
    c, s = math.cos(a), math.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def level_matrix(fr):
    px, py, pz, rx, ry, rz = fr[:6]
    pos = np.array([px, pz, py]) / 1000.0
    p = math.radians(-rx / 1000.0); d = math.radians(-rz / 1000.0); r = math.radians(-ry / 1000.0)
    return Rx(p) @ Ry(d) @ Rz(r), pos


def main():
    pie, out = sys.argv[1], sys.argv[2]
    frame = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    yaw = math.radians(float(sys.argv[4]) if len(sys.argv) > 4 else 35.0)
    pitch = math.radians(float(sys.argv[5]) if len(sys.argv) > 5 else 25.0)
    W = int(sys.argv[6]) if len(sys.argv) > 6 else 900
    H = int(sys.argv[7]) if len(sys.argv) > 7 else 600
    fixscale = float(sys.argv[8]) if len(sys.argv) > 8 else 0.0
    levels, tex = load(pie)
    td = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(pie)))), 'modtex')
    T = np.asarray(Image.open(os.path.join(td, tex)).convert('RGB'), float) / 255.0
    base = tex[:-4]
    sp_path = os.path.join(td, base + '_spec.png')
    Sp = np.asarray(Image.open(sp_path).convert('L'), float) / 255.0 if os.path.exists(sp_path) else np.zeros(T.shape[:2])
    gp = os.path.join(td, base + '_glow.png')
    G = np.asarray(Image.open(gp).convert('RGB'), float) / 255.0 if os.path.exists(gp) else np.zeros_like(T)
    th, tw = T.shape[:2]
    allP, polys = [], []
    off = 0
    for lv in levels:
        P = lv['pts']
        if lv['frames']:
            R, t = level_matrix(lv['frames'][frame % len(lv['frames'])])
            P = (R @ P.T).T + t
        allP.append(P)
        polys += [([i + off for i in ids], uv) for ids, uv in lv['polys']]
        off += len(P)
    P = np.concatenate(allP)
    cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)
    R = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rp = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    V = (Rp @ R @ P.T).T
    mn, mx = V.min(0), V.max(0)
    scale = fixscale if fixscale > 0 else 0.9 * min(W / (mx[0] - mn[0]), H / (mx[1] - mn[1]))
    cx0 = 0.0 if fixscale > 0 else (mn[0] + mx[0]) / 2
    cy0 = (Rp @ R @ np.array([0, 25.0, 0]))[1] if fixscale > 0 else (mn[1] + mx[1]) / 2
    sx = (V[:, 0] - cx0) * scale + W / 2
    syy = H / 2 - (V[:, 1] - cy0) * scale
    zb = np.full((H, W), -1e9); img = np.zeros((H, W, 3)); img[:] = (0.62, 0.64, 0.66)
    # Boden (y = 0) als duenne Linie im Bild andeuten: Schatten weglassen, nur Hintergrund
    sun = np.array([0.45, 0.75, -0.5]); sun /= np.linalg.norm(sun)
    view = Rp @ R
    for ids, uv in polys:
        a, b, c = ids[:3]
        x = np.array([sx[a], sx[b], sx[c]]); y = np.array([syy[a], syy[b], syy[c]]); z = np.array([V[a, 2], V[b, 2], V[c, 2]])
        n = np.cross(P[b] - P[a], P[c] - P[a]); ln = np.linalg.norm(n)
        if ln < 1e-12:
            continue
        n /= ln
        nv = view @ n
        if nv[2] <= 0:
            continue
        x0, x1 = int(max(0, math.floor(x.min()))), int(min(W - 1, math.ceil(x.max())))
        y0, y1 = int(max(0, math.floor(y.min()))), int(min(H - 1, math.ceil(y.max())))
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        den = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
        if abs(den) < 1e-9:
            continue
        l0 = ((y[1] - y[2]) * (xs - x[2]) + (x[2] - x[1]) * (ys - y[2])) / den
        l1 = ((y[2] - y[0]) * (xs - x[2]) + (x[0] - x[2]) * (ys - y[2])) / den
        l2 = 1 - l0 - l1
        m = (l0 >= 0) & (l1 >= 0) & (l2 >= 0)
        if not m.any():
            continue
        zz = l0 * z[0] + l1 * z[1] + l2 * z[2]
        sub = zb[y0:y1 + 1, x0:x1 + 1]
        m &= zz > sub
        if not m.any():
            continue
        u = l0 * uv[0][0] + l1 * uv[1][0] + l2 * uv[2][0]
        v = l0 * uv[0][1] + l1 * uv[1][1] + l2 * uv[2][1]
        tx = np.clip((u * tw).astype(int), 0, tw - 1); ty = np.clip((v * th).astype(int), 0, th - 1)
        alb = T[ty, tx]; spv = Sp[ty, tx]; gl = G[ty, tx]
        dif = max(0.0, float(np.dot(n, sun)))
        hv = sun + np.linalg.inv(view) @ np.array([0, 0, 1.0]); hv /= np.linalg.norm(hv)
        spec = max(0.0, float(np.dot(n, hv))) ** 40
        col = alb * (0.42 + 0.72 * dif) + spv[..., None] * spec * 0.9 + gl * 0.8
        sub[m] = zz[m]
        im = img[y0:y1 + 1, x0:x1 + 1]
        im[m] = col[m]
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(out)


if __name__ == '__main__':
    main()
