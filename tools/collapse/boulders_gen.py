#!/usr/bin/env python3
"""boulders_gen.py - Felsbrocken fuer den Untergrund (Engine modcrystals: Deko an Waenden und auf dem Boden; modrubble: Abbau-Brocken).

Nutzer 10.12. 22:26: "auf dem Boden ab und zu (wenig), und den Raendern immer Felsbrocken unterschiedlicher Groesse und in Gruppen
verteilen. aber auch in kleinen Gruppen erscheinen lassen. Beim Abbau sollen auch solche Brocken herunterfallen auf den Boden, die dann
'weggeraeumt' werden muessen von den Radladern."

Eigene Modelle: verbeulte Ikosaeder-Kugeln (2x unterteilt), mit Rauschen verformt, unten abgeflacht, weiche Normalen (je Ecke gemittelt).
Textur page-2973-modboulder{,_spec}.png: braungraues Gestein (Farben wie das Untergrund-Gestein im Gelaende-Shader). Abbildung je Dreieck
nach der Hauptachse (Box-Projektion), je Modell stetig in 0..1.
  modboulder_s1..3.pie  einzelne Brocken (Halbmesser ~10-28)
  modboulder_g1..3.pie  Gruppen (3-8 Brocken verschiedener Groesse)
  modrubble1..2.pie     Abbau-Brocken (frisch, kantiger, etwas heller) fuer modrubble
Aufruf: python3 tools/collapse/boulders_gen.py
"""
import math, os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base")
PAGE = "page-2973-modboulder"
T = 256
rng = np.random.default_rng(2973)


def periodic_noise(size, scale, seed):
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(size)
    fx, fy = np.meshgrid(f, f)
    k = np.hypot(fx, fy)
    amp = np.where(k > 0, 1.0 / (k * size / scale + 1.0) ** 2.2, 0)
    ph = r.uniform(0, 2 * np.pi, (size, size))
    n = np.real(np.fft.ifft2(amp * np.exp(1j * ph)))
    return (n - n.min()) / (n.max() - n.min())


def page():
    big = periodic_noise(T, 6, 1)
    mid = periodic_noise(T, 20, 2)
    fine = periodic_noise(T, 70, 3)
    dark = np.array([0.25, 0.19, 0.15]); light = np.array([0.52, 0.43, 0.34]); warm = np.array([0.56, 0.37, 0.22])
    t = np.clip((mid * 0.7 + big * 0.3 - 0.25) / 0.5, 0, 1)[..., None]
    c = dark * (1 - t) + light * t
    c = c * (1 - 0.3 * np.clip((big - 0.55) / 0.3, 0, 1)[..., None]) + warm * 0.3 * np.clip((big - 0.55) / 0.3, 0, 1)[..., None]
    c *= (0.82 + 0.3 * fine)[..., None]
    # feine dunkle Adern/Risse
    cr = np.abs(np.sin((mid * 9 + big * 5) * np.pi)) < 0.05
    c = np.where(cr[..., None], c * 0.6, c)
    col = c
    spec = 0.10 + 0.14 * fine
    d = os.path.join(ROOT, "modtex")
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + ".png"))
    Image.fromarray((np.clip(spec, 0, 1) * 255).astype(np.uint8)).convert("RGB").save(os.path.join(d, PAGE + "_spec.png"))


def icosphere(level):
    t = (1 + 5 ** 0.5) / 2
    V = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    V = [np.array(v, float) / np.linalg.norm(v) for v in V]
    F = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
         (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    for _ in range(level):
        cache = {}
        def mid(a, b):
            key = (min(a, b), max(a, b))
            if key not in cache:
                m = V[a] + V[b]
                V.append(m / np.linalg.norm(m))
                cache[key] = len(V) - 1
            return cache[key]
        F2 = []
        for a, b, c in F:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
            F2 += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        F = F2
    return np.array(V), F


def vnoise3(p, seed):
    # einfaches glattes 3D-Rauschen ueber zufaellige Sinuswellen
    r = np.random.default_rng(seed)
    s = 0.0
    for i in range(6):
        d = r.normal(size=3); d /= np.linalg.norm(d)
        f = 1.3 * 1.9 ** i
        s += np.sin(p @ d * f + r.uniform(0, 6.28)) / 1.8 ** i
    return s


class Mesh:
    def __init__(self):
        self.P, self.N, self.F = [], [], []


def boulder(m, centre, radius, seed, flat=0.35, sharp=False):
    V, F = icosphere(2)
    r = np.random.default_rng(seed)
    stretch = np.array([r.uniform(0.85, 1.25), r.uniform(0.6, 0.95), r.uniform(0.85, 1.25)])
    disp = np.array([vnoise3(v * 1.6, seed) for v in V])
    amp = 0.22 if sharp else 0.19
    P = V * (1 + amp * disp / 1.6)[:, None] * stretch * radius
    # kantig: Ecken auf Ebenen zusammenziehen (Bruchflaechen) - Abbau-Brocken stark, Deko-Brocken leicht (sonst "Kartoffeln")
    for _ in range(4 if sharp else 3):
        d = r.normal(size=3); d /= np.linalg.norm(d)
        h = P @ d
        cut = np.quantile(h, 0.82 if sharp else 0.86)
        P -= np.outer(np.maximum(h - cut, 0) * (0.85 if sharp else 0.7), d)
    # unten abflachen und etwas eingraben
    bottom = -radius * stretch[1] * (1 - flat)
    P[:, 1] = np.maximum(P[:, 1], bottom)
    P[:, 1] -= bottom + radius * 0.08
    ang = r.uniform(0, 6.28)
    rot = np.array([[math.cos(ang), 0, math.sin(ang)], [0, 1, 0], [-math.sin(ang), 0, math.cos(ang)]])
    P = P @ rot.T + np.asarray(centre, float)
    # weiche Normalen
    N = np.zeros_like(P)
    for a, b, c in F:
        n = np.cross(P[b] - P[a], P[c] - P[a])
        N[a] += n; N[b] += n; N[c] += n
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    base = len(m.P)
    m.P += [tuple(p) for p in P]
    m.N += [tuple(n) for n in N]
    for a, b, c in F:
        pa, pb, pc = P[a], P[b], P[c]
        n = np.cross(pb - pa, pc - pa)
        ax = int(np.argmax(np.abs(n)))
        idx = [i for i in range(3) if i != ax]
        uvs = [(p[idx[0]], p[idx[1]]) for p in (pa, pb, pc)]
        m.F.append((base + a, base + b, base + c, (uvs[0], uvs[1], uvs[2])))   # WZ-Vorderseite: aussen gegen den Uhrzeigersinn (wie das Ikosaeder)


def write_pie(m, name):
    # Box-Projektion: alle Koordinaten eines Modells in einen gemeinsamen Bereich 0..1 (stetig, kein Umbruch an Kachelgrenzen)
    allc = [c for (_, _, _, uvs) in m.F for uv in uvs for c in uv]
    lo, hi = min(allc), max(allc)
    sc = 0.98 / max(hi - lo, 60.0)
    m.F = [(a, b, c, tuple(((uv[0] - lo) * sc + 0.01, (uv[1] - lo) * sc + 0.01) for uv in uvs)) for (a, b, c, uvs) in m.F]
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s.png 0 0" % PAGE, "SPECULARMAP 0 %s_spec.png" % PAGE, "LEVELS 1", "LEVEL 1",
         "POINTS %d" % len(m.P)]
    L += ["\t%.2f %.2f %.2f" % p for p in m.P]
    L.append("NORMALS %d" % len(m.F))
    L += ["\t" + " ".join("%.4f %.4f %.4f" % m.N[i] for i in (a, b, c)) for (a, b, c, _) in m.F]
    L.append("POLYGONS %d" % len(m.F))
    L += ["\t200 3 %d %d %d " % (a, b, c) + " ".join("%.5f %.5f" % uv for uv in uvs) for (a, b, c, uvs) in m.F]
    os.makedirs(os.path.join(ROOT, "features"), exist_ok=True)
    open(os.path.join(ROOT, "features", name), "w").write("\n".join(L) + "\n")
    print(name, "Punkte", len(m.P), "Dreiecke", len(m.F))


def group(seed, n, spread, rmin, rmax):
    r = np.random.default_rng(seed)
    m = Mesh()
    for i in range(n):
        ang, rad = r.uniform(0, 6.28), spread * math.sqrt(r.random())
        rr = r.uniform(rmin, rmax) * (1.4 if i == 0 else 1.0)
        boulder(m, (math.cos(ang) * rad, 0, math.sin(ang) * rad), rr, seed * 31 + i)
    return m


if __name__ == "__main__":
    page()
    for i, rad in enumerate((11, 18, 28), 1):
        m = Mesh(); boulder(m, (0, 0, 0), rad, 100 + i); write_pie(m, "modboulder_s%d.pie" % i)
    write_pie(group(201, 4, 26, 7, 15), "modboulder_g1.pie")
    write_pie(group(202, 7, 42, 5, 14), "modboulder_g2.pie")
    write_pie(group(203, 3, 20, 12, 22), "modboulder_g3.pie")
    for i in (1, 2):
        m = Mesh()
        boulder(m, (0, 0, 0), 16 + 4 * i, 300 + i, flat=0.3, sharp=True)
        boulder(m, (18, 0, 10), 8, 310 + i, sharp=True)
        boulder(m, (-14, 0, -12), 6, 320 + i, sharp=True)
        write_pie(m, "modrubble%d.pie" % i)
