#!/usr/bin/env python3
# Erzeugt das Wellrohr-Segment des Ladekabels und seine Textur fuer Collapse Protocol (Anschlussring: cablering_gen.py).
# Ausgabe: data/base/features/modcableseg.pie, data/base/modtex/page-2921-modcable{,_spec}.png
import math, random, sys
from PIL import Image

ROOT = sys.argv[1] if len(sys.argv) > 1 else __import__('os').path.abspath(__import__('os').path.join(__import__('os').path.dirname(__file__), '..', '..'))
TEX = 'page-2921-modcable.png'
SPEC = 'page-2921-modcable_spec.png'
SEG = 5.0
RAD = 1.8

# Texturbereiche (v von oben): Kabel 0..0.5, gebuerstetes Metall 0.5..0.7, dunkles Metall 0.7..0.8, Weiss (Leuchten) 0.8..1
REG = {'cable': (0.004, 0.496), 'metal': (0.51, 0.69), 'dark': (0.71, 0.79), 'white': (0.82, 0.98)}
RIBS = 3   # Wellrohr: Rippen je Segment


class Mesh:
    def __init__(self):
        self.pts, self.polys = [], []

    def pt(self, p):
        self.pts.append(tuple(round(c, 4) for c in p))
        return len(self.pts) - 1

    def tri(self, a, b, c):   # a/b/c = (index, (u, v), normal)
        self.polys.append((a, b, c))

    def write(self, path, tex, spec, nm=None):
        o = ['PIE 3', 'TYPE 200', 'TEXTURE 0 %s 0 0' % tex]
        if nm:
            o.append('NORMALMAP 0 %s' % nm)
        if spec:
            o.append('SPECULARMAP 0 %s' % spec)
        o += ['LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(self.pts)]
        o += ['\t%g %g %g' % p for p in self.pts]
        o.append('NORMALS %d' % len(self.polys))
        o += ['\t' + ' '.join('%g %g %g' % tuple(round(c, 5) for c in v[2]) for v in t) for t in self.polys]
        o.append('POLYGONS %d' % len(self.polys))
        o += ['\t200 3 %d %d %d ' % tuple(v[0] for v in t) + ' '.join('%g %g' % tuple(round(c, 5) for c in v[1]) for v in t) for t in self.polys]
        open(path, 'w').write('\n'.join(o) + '\n')

    def volume(self):
        s = 0.0
        for t in self.polys:
            a, b, c = (self.pts[v[0]] for v in t)
            s += a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])
        return s / 6


def norm(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / l for c in v)


def lathe(m, rings, sides, vmap, smooth_profile=True, cx=0.0, cy=0.0):
    """rings: Liste (z, r, Bereich); Achse +z. Normale rechts der Laufrichtung des Profils (radial = dz, axial = -dr):
    vorwaerts = aussen, Stufe nach aussen = nach hinten, Stirnflaeche nach innen = nach vorn, Bohrung rueckwaerts = nach innen."""
    n = len(rings)
    def prof_dir(i, j):
        dz, dr = rings[j][0] - rings[i][0], rings[j][1] - rings[i][1]
        l = math.hypot(dz, dr) or 1.0
        return dz / l, dr / l
    ring_n = []
    for i in range(n):
        a, b = max(0, i - 1), min(n - 1, i + 1)
        dz, dr = prof_dir(a, b)
        ring_n.append((dz, -dr))
    for i in range(n - 1):
        z0, r0, g0 = rings[i]
        z1, r1, g1 = rings[i + 1]
        if abs(z1 - z0) < 1e-6 and abs(r1 - r0) < 1e-6:
            continue
        bz, br = prof_dir(i, i + 1)
        band = (bz, -br)
        n0 = ring_n[i] if smooth_profile else band
        n1 = ring_n[i + 1] if smooth_profile else band
        for k in range(sides):
            ta, tb = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
            ua, ub = k / sides, (k + 1) / sides
            def P(z, r, t):
                return (cx + r * math.cos(t), cy + r * math.sin(t), z)
            def N(t, nn):
                return norm((math.cos(t) * nn[0], math.sin(t) * nn[0], nn[1]))
            va, vb = vmap(i, z0, g0), vmap(i + 1, z1, g1)
            A = (m.pt(P(z0, r0, ta)), (ua, va), N(ta, n0))
            B = (m.pt(P(z0, r0, tb)), (ub, va), N(tb, n0))
            C = (m.pt(P(z1, r1, tb)), (ub, vb), N(tb, n1))
            D = (m.pt(P(z1, r1, ta)), (ua, vb), N(ta, n1))
            if r0 > 1e-6:
                m.tri(A, B, C)
            if r1 > 1e-6:
                m.tri(A, C, D)
            elif r0 <= 1e-6:
                pass


def segment():
    m = Mesh()
    # (07.12. 00:47 sparsam) 4 Ringe je Rippe, 10 Seiten = 240 Dreiecke je Segment; weiche Normalen runden die Rippen
    period = [(0.0, 0.8), (0.2, 0.93), (0.5, 1.0), (0.8, 0.93)]
    rings = []
    for k in range(RIBS):
        for t, r in period:
            rings.append((SEG * (k + t) / RIBS, RAD * r, 'cable'))
    rings.append((SEG, RAD * 0.78, 'cable'))
    lo, hi = REG['cable']
    lathe(m, rings, 10, lambda i, z, g: lo + (hi - lo) * z / SEG)
    return m


def texture():
    W = H = 256
    rnd = random.Random(2921)
    col = Image.new('RGB', (W, H))
    spc = Image.new('RGB', (W, H))
    cp, sp = col.load(), spc.load()
    noise = [[rnd.uniform(-1, 1) for _ in range(W)] for _ in range(H)]
    def smooth(x, y):
        return (noise[y][x] * 2 + noise[y][(x + 1) % W] + noise[y][(x - 1) % W] + noise[(y + 1) % H][x] + noise[(y - 1) % H][x]) / 6
    for y in range(H):
        for x in range(W):
            v = (y + 0.5) / H
            n = smooth(x, y)
            if v < 0.5:          # Wellrohr: glaenzend schwarzgrauer Kunststoff, Taeler dunkel und matter
                t = (v / 0.5 * RIBS) % 1.0
                crest = 0.5 - 0.5 * math.cos(2 * math.pi * t)
                ao = 0.45 + 0.55 * crest ** 0.7
                c = tuple(int(max(0, min(255, b * ao + 2.5 * n))) for b in (50, 52, 57))
                s_ = int(60 + 195 * crest ** 0.6 + 5 * n)
            elif v < 0.7:        # gebuerstetes Metall (Stutzen)
                brush = noise[y][x] * 0.5 + noise[y][(x + 2) % W] * 0.3 + noise[y][(x + 5) % W] * 0.2
                c = tuple(int(b + 12 * brush) for b in (168, 172, 180))
                s_ = int(240 + 15 * brush)
            elif v < 0.8:        # dunkles Metall (Rille, Bohrung)
                c = tuple(int(b + 4 * n) for b in (38, 40, 44))
                s_ = int(110 + 10 * n)
            else:                # Weiss (Leuchten, wird eingefaerbt)
                c = (250, 250, 250)
                s_ = 255
            cp[x, y] = c
            sp[x, y] = (max(0, min(255, s_)),) * 3
    col.save('%s/data/base/modtex/%s' % (ROOT, TEX))
    spc.save('%s/data/base/modtex/%s' % (ROOT, SPEC))


if __name__ == '__main__':
    for name, mesh, spec in (('modcableseg', segment(), SPEC),):
        vol = mesh.volume()
        print(name, 'Punkte', len(mesh.pts), 'Dreiecke', len(mesh.polys), 'Volumen %.1f' % vol)
        mesh.write('%s/data/base/features/%s.pie' % (ROOT, name), TEX, spec)
    texture()
    print('ok')
