#!/usr/bin/env python3
"""voxrock_gen.py - Felstextur fuer das Blockvolumen (modvoxel, Nutzer 11.12. 19:02/19:08/19:09: gegrabene Gaenge mit runden,
unregelmaessigen Felswaenden).

Das Felsbild (512 x 512, nahtlos wiederholbar) liegt 2 x 2-mal in der Seite (1024 x 1024): modvoxel legt jedes Dreieck mit
Kastenprojektion hinein, ohne dass die Textur wiederholt werden muss (Modelle werden ohne Wiederholung abgetastet).
Braunes, geschichtetes Gestein wie die Untergrund-Waende: grosse Buckel, Schichtung, Risse, Koernung, einzelne helle Quarzadern.
Ausgabe: data/base/modtex/page-2993-voxrock.png, _nm.png (Normalen aus der Hoehe), _spec.png (feucht glaenzende Risse, sonst matt).
"""
import os

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(ROOT, 'data', 'base', 'modtex')
N = 512
rng = np.random.default_rng(29931)


def tile_noise(freq, seed):
    """nahtloses Wertrauschen (Gitter freq x freq, bikubisch geglaettet)"""
    r = np.random.default_rng(seed).random((freq, freq)).astype(np.float32)
    x = np.arange(N, dtype=np.float32) * freq / N
    i0 = np.floor(x).astype(int)
    t = x - i0
    t = t * t * (3 - 2 * t)
    i1 = (i0 + 1) % freq
    a = r[i0][:, i0] * (1 - t)[None, :] + r[i0][:, i1] * t[None, :]
    b = r[i1][:, i0] * (1 - t)[None, :] + r[i1][:, i1] * t[None, :]
    return a * (1 - t)[:, None] + b * t[:, None]


def fbm(base, octaves, seed, gain=0.5):
    s = np.zeros((N, N), np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        s += amp * tile_noise(base * (2 ** o), seed + o * 101)
        tot += amp
        amp *= gain
    return s / tot


def main():
    os.makedirs(OUT, exist_ok=True)
    big = fbm(4, 3, 11)
    mid = fbm(8, 4, 23)
    fine = fbm(32, 3, 37)
    grit = tile_noise(128, 41) * 0.6 + tile_noise(256, 43) * 0.4
    yy = np.arange(N, dtype=np.float32)[:, None] / N
    # Schichtung (leicht gewellt, nahtlos)
    warp = (fbm(4, 2, 53) - 0.5) * 0.18
    strata = 0.5 + 0.5 * np.sin((yy + warp) * 2 * np.pi * 9.0)
    strata = strata ** 3
    # Risse: Taeler eines gestreckten Rauschens
    cr = np.abs(fbm(12, 4, 61) - 0.5) * 2
    cracks = np.clip(1 - cr / 0.07, 0, 1) ** 2
    cr2 = np.abs(fbm(20, 3, 67) - 0.5) * 2
    cracks = np.maximum(cracks, np.clip(1 - cr2 / 0.05, 0, 1) ** 2 * 0.7)
    # Hoehe
    h = 0.55 * big + 0.25 * mid + 0.10 * fine + 0.04 * grit - 0.06 * strata - 0.22 * cracks
    # Quarzadern (selten, schmal, hell)
    vein = np.clip(1 - np.abs(fbm(6, 3, 71) - 0.5) / 0.012, 0, 1) * (fbm(3, 2, 73) > 0.66)
    # Farbe: warmes Braun, dunkle Schichten, graue Partien, Risse dunkel
    # (Nutzer 11.12. 21:39 "die farbe im Tunnel soll viel dunkelbrauner (und dunkler) werden")
    c1 = np.array([78, 52, 34], np.float32)
    c2 = np.array([50, 33, 22], np.float32)
    c3 = np.array([70, 58, 48], np.float32)
    k = np.clip((mid - 0.35) / 0.3, 0, 1)[..., None]
    col = c1 * (1 - k) + c2 * k
    gk = np.clip((big - 0.55) / 0.2, 0, 1)[..., None] * 0.35
    col = col * (1 - gk) + c3 * gk
    col *= (0.86 + 0.28 * fine[..., None]) * (0.92 + 0.16 * grit[..., None])
    col *= (1 - 0.10 * strata[..., None])
    col *= (1 - 0.55 * cracks[..., None])
    col = col * (1 - vein[..., None] * 0.4) + np.array([150, 134, 112], np.float32) * vein[..., None] * 0.4
    # eingebackene Verdeckung: Mulden dunkler
    ao = np.clip(0.75 + (h - 0.45) * 1.2, 0.55, 1.05)
    col *= ao[..., None]
    col = np.clip(col, 0, 255).astype(np.uint8)
    # Normalen (nahtlos durch Wickeln)
    hs = h * 6.0
    dx = (np.roll(hs, -1, 1) - np.roll(hs, 1, 1)) * 0.5
    dy = (np.roll(hs, -1, 0) - np.roll(hs, 1, 0)) * 0.5
    n = np.stack([-dx, dy, np.ones_like(hs)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    nm = ((n * 0.5 + 0.5) * 255).astype(np.uint8)
    spec = np.clip(18 + 70 * cracks + 40 * vein + 10 * fine, 0, 255).astype(np.uint8)

    def tile2(a):
        return np.concatenate([np.concatenate([a, a], 1)] * 2, 0)

    Image.fromarray(tile2(col)).save(os.path.join(OUT, 'page-2993-voxrock.png'))
    Image.fromarray(tile2(nm)).save(os.path.join(OUT, 'page-2993-voxrock_nm.png'))
    Image.fromarray(tile2(np.stack([spec] * 3, -1))).save(os.path.join(OUT, 'page-2993-voxrock_spec.png'))
    print('ok')


if __name__ == '__main__':
    main()
