"""shockwave.py OUT - (Wunsch 22.11. 21:19) Druckwelle grosser Oel-/Munitionsexplosionen (Engine modshockwave.cpp).
"Wir haben ja schon einen Dome bei der Supreme-Commander-Schildkuppel. Vielleicht koennte man die zweckentfremden."
 - effects/modshockdome.pie: dieselbe Halbkugel wie die Schildkuppel (shields.py: Radius 100, 48 Segmente, 14 Ringe, beidseitig),
   aber eine Texturflaeche rundherum und eigene Textur
 - effects/modshockring.pie: flacher Bodenring am Fuss der Welle (Radius 80..104)
 - texpages/page-1398-shockwave.png (256 x 256): oben die Haut der Welle - glatt, warmweiss, oben fast unsichtbar, zum Boden hin hell,
   feine senkrechte Schlieren (nahtlos rundherum); unten das Profil des Bodenrings (weicher heller Kamm)
Additiv gezeichnet (schwarz = durchsichtig).   shockwave.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
PAGE = "page-1398-shockwave.png"
N = 256
rng = np.random.default_rng(1398)


def periodic_noise(n, knots, amp):
    """nahtlos rundherum: Zufallswerte an Stuetzstellen, periodisch weich (Kosinus) interpoliert"""
    k = rng.uniform(-amp, amp, knots)
    out = np.zeros(n, np.float32)
    for i in range(n):
        f = i / n * knots
        a = int(f) % knots; b = (a + 1) % knots; t = f - int(f)
        t = (1 - math.cos(t * math.pi)) / 2
        out[i] = k[a] * (1 - t) + k[b] * t
    return out


img = np.zeros((N, N, 4), np.float32)
# --- Haut der Welle (Zeilen 0..127: 0 = Spitze, 127 = Boden)
H = 128
v = (np.arange(H, dtype=np.float32) + 0.5) / H
prof = 0.10 + 0.90 * np.clip((v - 0.25) / 0.75, 0, 1) ** 1.7     # nach unten heller
prof[-6:] *= np.linspace(1.0, 0.75, 6)                            # ganz unten weich auslaufen (Bodenring uebernimmt)
streak = 1.0 + periodic_noise(N, 48, 0.22) + periodic_noise(N, 13, 0.12)
fine = 1.0 + 0.10 * np.sin(np.linspace(0, 2 * math.pi * 7, H))[:, None] * periodic_noise(N, 24, 1.0)[None, :]
skin = np.clip(prof[:, None] * streak[None, :] * fine, 0, 1)
col = np.array([255, 244, 226], np.float32)
img[:H, :, :3] = skin[..., None] * col
img[:H, :, 3] = skin * 255
# --- Bodenring (Zeilen 128..255: innen -> aussen)
R = N - H
w = (np.arange(R, dtype=np.float32) + 0.5) / R
ring = np.exp(-((w - 0.62) / 0.20) ** 2) + 0.35 * np.exp(-((w - 0.30) / 0.22) ** 2)
ring = ring / ring.max()
rs = 1.0 + periodic_noise(N, 32, 0.25)
rr = np.clip(ring[:, None] * rs[None, :], 0, 1)
colr = np.array([255, 236, 205], np.float32)
img[H:, :, :3] = rr[..., None] * colr
img[H:, :, 3] = rr * 255
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "texpages", PAGE))


class Model:
    def __init__(self):
        self.pts, self.tris = [], []

    def p(self, x, y, z):
        self.pts.append((x, y, z)); return len(self.pts) - 1

    def tri(self, a, b, c, ua, ub, uc):
        self.tris.append((a, b, c, ua, ub, uc))

    def text(self):
        out = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % q for q in self.pts]
        out.append("POLYGONS %d" % len(self.tris))
        for (a, b, c, ua, ub, uc) in self.tris:
            out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
        return "\n".join(out) + "\n"


def uv(px, py):
    return (px / N, py / N)


def dome():
    m = Model()
    SEG, RING = 48, 14
    idx = {}
    for j in range(RING + 1):
        lat = (math.pi / 2) * (1 - j / RING)
        for i in range(SEG + 1):
            lon = 2 * math.pi * i / SEG
            idx[(i, j)] = m.p(100 * math.cos(lat) * math.cos(lon), 100 * math.sin(lat), 100 * math.cos(lat) * math.sin(lon))
    for j in range(RING):
        for i in range(SEG):
            a, b, c, d = idx[(i, j)], idx[(i + 1, j)], idx[(i + 1, j + 1)], idx[(i, j + 1)]
            u0, u1 = i / SEG * N, (i + 1) / SEG * N
            v0, v1 = 0.5 + j / RING * (H - 1), 0.5 + (j + 1) / RING * (H - 1)
            A, B, C, D = uv(u0, v0), uv(u1, v0), uv(u1, v1), uv(u0, v1)
            m.tri(a, b, c, A, B, C); m.tri(a, c, d, A, C, D)
            m.tri(a, c, b, A, C, B); m.tri(a, d, c, A, D, C)          # Rueckseite (innen sichtbar)
    return m


def ring():
    m = Model()
    SEG = 64
    for i in range(SEG):
        a0, a1 = 2 * math.pi * i / SEG, 2 * math.pi * (i + 1) / SEG
        q = [m.p(r * math.cos(a), 0.6, r * math.sin(a)) for r in (80.0, 104.0) for a in (a0, a1)]
        u0, u1 = i / SEG * N, (i + 1) / SEG * N
        A, B, C, D = uv(u0, H + 0.5), uv(u1, H + 0.5), uv(u1, N - 0.5), uv(u0, N - 0.5)
        # q: innen a0, innen a1, aussen a0, aussen a1
        m.tri(q[0], q[1], q[3], A, B, C); m.tri(q[0], q[3], q[2], A, C, D)
        m.tri(q[0], q[3], q[1], A, C, B); m.tri(q[0], q[2], q[3], A, D, C)
    return m


os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
open(os.path.join(OUT, "effects", "modshockdome.pie"), "w").write(dome().text())
open(os.path.join(OUT, "effects", "modshockring.pie"), "w").write(ring().text())
print("Druckwelle: modshockdome.pie / modshockring.pie, %s" % PAGE)
