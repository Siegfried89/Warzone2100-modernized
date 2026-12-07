#!/usr/bin/env python3
# AAA-Anschlussring am Ende des Ladekabels (Collapse Protocol, Nutzer 06.12. 23:46 "den Metallring SUPER AAA ausschauen lassen, mit allem
# was dazu gehoert"): Gummi-Knickschutz, Quetschhuelse mit Crimp-Rillen, Uebergang mit Hohlkehle, geraendelter Griffring, Stirnlippe mit
# Bohrung mit Isolierboden, vier vergoldete Kontaktbolzen + Mittelkontakt. (07.12. 00:47) sparsam: ~450 Dreiecke, Feinheiten als Normalenkarte.
# Eigene Texturseite (1024): Farbe, Normalenkarte (Raendel, Drehriefen, Gummi), Glanzkarte.
# Ausgabe: data/base/features/modcableplug.pie, modcableglow.pie, data/base/modtex/page-2922-modcablering{,_nm,_spec}.png
import math, sys
import numpy as np
from PIL import Image

sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from cable3d_gen import Mesh, lathe, norm   # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 else __import__('os').path.abspath(__import__('os').path.join(__import__('os').path.dirname(__file__), '..', '..'))
TEX, NM, SPEC = 'page-2922-modcablering.png', 'page-2922-modcablering_nm.png', 'page-2922-modcablering_spec.png'
PLUG_LEN = 2.6
SIDES = 14   # (Nutzer 07.12. 00:47 "bei so einem klitzekleinen Detail nicht uebertreiben") - Feinheiten in der Normalenkarte
# Bereiche (v): Gummi, Stahl gedreht, Raendel, Isolierung, Gold, Leuchten
REG = {'rubber': (0.005, 0.145), 'steel': (0.155, 0.395), 'knurl': (0.405, 0.595), 'insul': (0.605, 0.695), 'gold': (0.705, 0.845), 'white': (0.86, 0.99)}


def vm_arc(rings):
    """v je Ring: innerhalb jedes Bereichs nach Profil-Bogenlaenge verteilt (gleichmaessige Drehriefen)"""
    acc = {}
    arc = [0.0]
    for i in range(1, len(rings)):
        arc.append(arc[-1] + math.hypot(rings[i][0] - rings[i - 1][0], rings[i][1] - rings[i - 1][1]))
    # Bogenlaenge je Bereich (fortlaufend ueber alle Stuecke dieses Bereichs)
    span = {}
    for i in range(len(rings) - 1):
        g = rings[i + 1][2]
        span[g] = span.get(g, 0.0) + arc[i + 1] - arc[i]
    pos = {}
    vs = []
    for i, (z, r, g) in enumerate(rings):
        lo, hi = REG[g]
        if i > 0 and rings[i][2] == rings[i - 1][2]:
            pos[g] = pos.get(g, 0.0) + arc[i] - arc[i - 1]
        vs.append(lo + (hi - lo) * min(1.0, pos.get(g, 0.0) / max(span.get(g, 1.0), 1e-6)))
    return lambda i, z, g: vs[i]


def plug():
    """sparsam (~450 Dreiecke): grobe Form als Geometrie, Raendel/Drehriefen/Koernung in der Normalenkarte"""
    m = Mesh()
    rings = [
        # Gummi-Knickschutz mit einem Wulst
        (-2.4, 1.86, 'rubber'), (-1.6, 2.06, 'rubber'), (-0.8, 1.98, 'rubber'), (0.0, 2.12, 'rubber'),
        # Quetschhuelse, Uebergang, Raendelring
        (0.0, 2.16, 'steel'), (0.9, 2.16, 'steel'), (1.18, 2.55, 'steel'),
        (1.18, 2.55, 'knurl'), (2.08, 2.55, 'knurl'),
        # Einstich, Stirnlippe, Stirnflaeche, Bohrung, Isolierboden
        (2.08, 2.44, 'steel'), (2.24, 2.62, 'steel'), (PLUG_LEN, 2.56, 'steel'), (PLUG_LEN, 2.0, 'steel'),
        (1.2, 1.96, 'steel'), (1.2, 1.96, 'insul'), (1.2, 0.0, 'insul'),
    ]
    lathe(m, rings, SIDES, vm_arc(rings), smooth_profile=False)
    # Kontaktbolzen: vergoldete Sechskant-Stifte (vier im Kreis, einer in der Mitte)
    def pin(cx, cy, r, z1):
        prof = [(1.2, r, 'gold'), (z1, r, 'gold'), (z1, 0.0, 'gold')]
        lathe(m, prof, 6, vm_arc(prof), smooth_profile=False, cx=cx, cy=cy)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        pin(1.08 * math.cos(a), 1.08 * math.sin(a), 0.24, 2.3)
    pin(0.0, 0.0, 0.3, 2.2)
    return m


def glow():
    m = Mesh()
    lo, hi = REG['white']
    v = (lo + hi) / 2
    # Leuchtkanal in der inneren Drehrille der Stirnseite
    lathe(m, [(PLUG_LEN - 0.02, 2.2, 'white'), (PLUG_LEN - 0.02, 2.11, 'white')], SIDES, lambda i, z, g: v, smooth_profile=False)
    return m


def textures():
    W = H = 1024
    rng = np.random.default_rng(2922)
    u = (np.arange(W) + 0.5) / W
    v = (np.arange(H) + 0.5) / H
    U, V = np.meshgrid(u, v)
    col = np.zeros((H, W, 3))
    spec = np.zeros((H, W))
    height = np.zeros((H, W))
    def region(name):
        lo, hi = REG[name]
        return (V >= lo - 0.004) & (V <= hi + 0.004), (V - lo) / (hi - lo)
    fine = rng.standard_normal((H, W))
    # entlang u geglaettetes Rauschen = umlaufende Drehriefen
    def blur_u(a, k):
        out = a.copy()
        for s in range(1, k):
            out += np.roll(a, s, axis=1) + np.roll(a, -s, axis=1)
        return out / (2 * k - 1)
    turned = blur_u(fine, 24)
    # Gummi: matt, feine Koernung
    msk, t = region('rubber')
    grain = blur_u(blur_u(fine.T, 2).T, 2)
    col[msk] = np.stack([22 + 3 * grain, 23 + 3 * grain, 25 + 3 * grain], -1)[msk]
    spec[msk] = (55 + 10 * grain)[msk]
    height[msk] = (0.004 * grain)[msk]
    # gedrehter Stahl: helle Drehriefen, sehr glaenzend
    msk, t = region('steel')
    lines = 0.5 + 0.5 * np.sin(V * H * 2.3) * 0.3 + turned * 0.6
    col[msk] = np.stack([172 + 10 * lines, 177 + 10 * lines, 186 + 11 * lines], -1)[msk]
    spec[msk] = (228 + 18 * lines)[msk]
    height[msk] = (0.0035 * np.sin(V * H * 2.3) + 0.002 * turned)[msk]
    # Raendel: Rautenmuster (72 um den Umfang), Spitzen blank, Taeler dunkel
    msk, t = region('knurl')
    N, M = 72, 4.5
    a1 = np.abs(((U * N + t * M) % 1.0) - 0.5) * 2
    a2 = np.abs(((U * N - t * M) % 1.0) - 0.5) * 2
    kn = np.minimum(a1, a2)   # 0 Tal .. 1 Spitze
    kn = np.clip(kn * 1.25, 0, 1)
    edge = np.clip(np.minimum(t, 1 - t) / 0.04, 0, 1)   # glatte Raender des Raendelbands
    kh = kn * edge + (1 - edge) * 1.0
    col[msk] = np.stack([118 + 70 * kh, 122 + 72 * kh, 130 + 74 * kh], -1)[msk]
    spec[msk] = (120 + 130 * kh)[msk]
    height[msk] = (0.07 * kh)[msk]
    # Isolierung: dunkler Kunststoff
    msk, t = region('insul')
    col[msk] = np.stack([30 + 3 * grain, 32 + 3 * grain, 36 + 3 * grain], -1)[msk]
    spec[msk] = (95 + 8 * grain)[msk]
    # Gold-Kontakte
    msk, t = region('gold')
    col[msk] = np.stack([214 + 8 * turned, 172 + 8 * turned, 86 + 6 * turned], -1)[msk]
    spec[msk] = 255
    height[msk] = (0.002 * turned)[msk]
    # Leuchten (wird eingefaerbt)
    msk, t = region('white')
    col[msk] = 250
    spec[msk] = 255
    # Normalenkarte aus der Hoehe (physikalische Massstaebe: Umfang ~16 Einheiten auf W, Bereiche ~1 Einheit auf ihre Hoehe)
    du = 16.0 / W
    dv = 1.0 / (0.19 * H)
    gx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) / (2 * du)
    gy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) / (2 * dv)
    n = np.stack([-gx, gy, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    nm = ((n * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)
    Image.fromarray(col.clip(0, 255).astype(np.uint8)).save('%s/data/base/modtex/%s' % (ROOT, TEX))
    Image.fromarray(nm).save('%s/data/base/modtex/%s' % (ROOT, NM))
    Image.fromarray(np.repeat(spec.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save('%s/data/base/modtex/%s' % (ROOT, SPEC))


if __name__ == '__main__':
    p = plug()
    print('modcableplug Punkte', len(p.pts), 'Dreiecke', len(p.polys), 'Volumen %.1f' % p.volume())
    p.write('%s/data/base/features/modcableplug.pie' % ROOT, TEX, SPEC, NM)
    g = glow()
    g.write('%s/data/base/features/modcableglow.pie' % ROOT, TEX, None)
    textures()
    print('ok')
