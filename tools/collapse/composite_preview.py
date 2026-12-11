#!/usr/bin/env python3
# Vorschau eines Verbundrumpfs (data/base/composites/*.json) aus den Original-PIE-Modellen: Draufsicht, Seite, Schraeg.
# Aufruf: comp_preview.py <composite.json> <out.png>
import json, math, os, sys
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
BODY = json.load(open(os.path.join(ROOT, 'stats/body.json')))
TEXC = {}


def find_pie(fn):
    for d in ['components/bodies', 'components/prop', 'components/weapons', 'structs', 'effects', 'features']:
        p = os.path.join(ROOT, d)
        for f in os.listdir(p):
            if f.lower() == fn.lower():
                return os.path.join(p, f)
    return None


def load_pie(path):
    L = open(path, errors='ignore').read().split('\n')
    ver = int(L[0].split()[1])
    pts, tris, tex, tw, th = [], [], None, 256, 256
    i = 0
    first_level = True
    while i < len(L):
        s = L[i].strip()
        if s.startswith('TEXTURE'):
            f = s.split(); tex = f[2]; tw, th = int(f[3]), int(f[4])
        if s.startswith('LEVEL ') and not s.startswith('LEVELS'):
            if not first_level:
                break
            first_level = False
        if s.startswith('POINTS'):
            n = int(s.split()[1]); pts = [list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)]; i += n
        elif s.startswith('POLYGONS'):
            n = int(s.split()[1])
            for k in range(n):
                f = L[i + 1 + k].split()
                cnt = int(f[1]); ids = list(map(int, f[2:2 + cnt]))
                flags = int(f[0], 16) if not f[0].isdigit() else int(f[0], 16)
                off = 2 + cnt
                if flags & 0x4000:   # Animation
                    off += 4
                uv = list(map(float, f[off:off + 2 * cnt]))
                if ver == 2:
                    uv = [uv[j] / (tw if j % 2 == 0 else th) for j in range(len(uv))]
                for j in range(1, cnt - 1):
                    tris.append(((ids[0], ids[j], ids[j + 1]), ((uv[0], uv[1]), (uv[2 * j], uv[2 * j + 1]), (uv[2 * j + 2], uv[2 * j + 3]))))
            i += n
        i += 1
    return np.array(pts), tris, tex


def tex_img(name):
    if name in TEXC:
        return TEXC[name]
    for d in ['texpages', 'modtex']:
        p = os.path.join(ROOT, d, name)
        if os.path.exists(p):
            TEXC[name] = np.asarray(Image.open(p).convert('RGB'), float) / 255.0
            return TEXC[name]
    TEXC[name] = np.full((4, 4, 3), 0.6)
    return TEXC[name]


def rot(axis, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    if axis == 'y':
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    if axis == 'x':
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def part_matrix(p):
    r = p.get('rot', [0, 0, 0])
    R = rot('y', r[0]) @ rot('x', r[1]) @ rot('z', r[2])
    st = np.array(p.get('stretch', [1, 1, 1]), float) * p.get('scale', 1.0)
    fl = p.get('flip', 0)
    if fl & 1: st[0] = -st[0]
    if fl & 2: st[1] = -st[1]
    if fl & 4: st[2] = -st[2]
    return R @ np.diag(st), np.array(p.get('pos', [0, 0, 0]), float)


def gather(comp):
    allp, alltri = [], []
    for p in comp['parts']:
        model = BODY.get(p['body'], {}).get('model')
        if model is None:
            print('unbekannt', p['body']); continue
        P, tris, tex = load_pie(find_pie(model))
        M, t = part_matrix(p)
        W = (M @ P.T).T + t
        mir = np.linalg.det(M) < 0
        T = tex_img(tex)
        for ids, uv in tris:
            if mir:
                ids = (ids[0], ids[2], ids[1]); uv = (uv[0], uv[2], uv[1])
            alltri.append((W[list(ids)], uv, T))
    return alltri


def render(tris, yaw, pitch, W, H, bounds=None):
    R = rot('x', pitch) @ rot('y', yaw)
    img = np.zeros((H, W, 3)); img[:] = (0.80, 0.82, 0.84)
    zb = np.full((H, W), -1e9)
    allv = np.concatenate([(R @ t[0].T).T for t in tris])
    mn, mx = allv.min(0), allv.max(0)
    sc = 0.9 * min(W / max(1, mx[0] - mn[0]), H / max(1, mx[1] - mn[1]))
    sun = np.array([0.4, 0.8, -0.45]); sun /= np.linalg.norm(sun)
    for V3, uv, T in tris:
        V = (R @ V3.T).T
        x = (V[:, 0] - (mn[0] + mx[0]) / 2) * sc + W / 2
        y = H / 2 - (V[:, 1] - (mn[1] + mx[1]) / 2) * sc
        z = V[:, 2]
        n = np.cross(V3[1] - V3[0], V3[2] - V3[0]); ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        n /= ln
        # Blick entlang +z (Kamera bei -z), PIE-Dreiecke im Uhrzeigersinn -> Normale nicht pruefen (doppelseitig)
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
        zz = -(l0 * z[0] + l1 * z[1] + l2 * z[2])
        sub = zb[y0:y1 + 1, x0:x1 + 1]
        m &= zz > sub
        if not m.any():
            continue
        u = l0 * uv[0][0] + l1 * uv[1][0] + l2 * uv[2][0]
        v = l0 * uv[0][1] + l1 * uv[1][1] + l2 * uv[2][1]
        th, tw = T.shape[:2]
        tx = np.clip((u * tw).astype(int), 0, tw - 1); ty = np.clip((v * th).astype(int), 0, th - 1)
        dif = abs(float(np.dot(n, sun)))
        col = T[ty, tx] * (0.45 + 0.7 * dif)
        sub[m] = zz[m]
        img[y0:y1 + 1, x0:x1 + 1][m] = col[m]
    return img


def main():
    comp = json.load(open(sys.argv[1]))
    tris = gather(comp)
    views = [render(tris, 0, 90, 600, 600), render(tris, 90, 0, 600, 300), render(tris, 0, 0, 600, 300), render(tris, 35, 28, 600, 600)]
    top = np.concatenate([views[0], views[3]], 1)
    bot = np.concatenate([views[1], views[2]], 1)
    out = np.concatenate([top, bot], 0)
    Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8)).save(sys.argv[2])
    allv = np.concatenate([t[0] for t in tris])
    print('min', allv.min(0).round(), 'max', allv.max(0).round())


if __name__ == '__main__':
    main()
