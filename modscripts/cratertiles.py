"""cratertiles.py OUT - Wunsch 17.11.: "Ausserdem fehlt die verbrannte schwarze und schwarzbraune (alternierend) Kratertextur."
Zwei Zusatzkacheln fuer die Einschlagkrater (Engine modterrain): verbrannter Boden, Mitte fast schwarz (Russ, Asche), zum Rand hin
leicht heller, mit Splittern und Rissen aus der WZ-Schuttkachel (Arizona 54). Kachel 0 schwarz, Kachel 1 schwarzbraun - die Engine
setzt sie im Schachbrett-Wechsel (je nach Lage) und dreht sie je Feld, damit nicht jeder Krater gleich aussieht.
Angehaengt an die Zusatzkacheln (texpages/modisland.txt, modisland-128/-64); mf/crater.txt = erste Kachelnummer + Anzahl.
Laeuft NACH concretetiles.py.   cratertiles.py OUT"""
import sys, os
import numpy as np
from PIL import Image

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); MFD = os.path.join(OUT, "mf")
os.makedirs(MFD, exist_ok=True)
SRC = "/home/claude/w/tex/texpages/tertilesc1hw-128/tile-54.png"
S = 128

src = np.asarray(Image.open(SRC).convert("RGB").resize((S, S), Image.LANCZOS), dtype=np.float64) / 255.0
lum = src @ np.array([0.299, 0.587, 0.114])
detail = (lum - lum.mean()) / max(lum.std(), 1e-3)          # Schutt-Struktur (Mittel 0)

rng = np.random.RandomState(1711)
yy, xx = np.mgrid[0:S, 0:S].astype(np.float64)
u, v = (xx + 0.5) / S - 0.5, (yy + 0.5) / S - 0.5
r = np.clip(np.hypot(u, v) / 0.5, 0, 1.6)                   # 0 Mitte .. 1 Kantenmitte


def blur(a, k):
    # einfache Box-Unschaerfe (kachelbar: Rand umlaufend)
    out = a.copy()
    for _ in range(2):
        acc = np.zeros_like(out)
        for dy in range(-k, k + 1):
            for dx in range(-k, k + 1):
                acc += np.roll(np.roll(out, dy, 0), dx, 1)
        out = acc / float((2 * k + 1) ** 2)
    return out


def make(base, ash, seed):
    rs = np.random.RandomState(seed)
    n1 = blur(rs.rand(S, S), 3); n1 = (n1 - n1.mean()) / max(n1.std(), 1e-3)
    n2 = rs.rand(S, S)
    # Mitte am dunkelsten (Russ), zum Rand etwas heller, unregelmaessig
    shade = 0.55 + 0.45 * np.clip(r + 0.10 * n1, 0, 1)
    tex = 1.0 + 0.22 * detail + 0.10 * n1
    rgb = np.array(base)[None, None, :] * (shade * tex)[..., None]
    # graue Ascheflecken und einzelne helle Splitter
    ashmask = np.clip((n1 - 0.9) * 0.8, 0, 1) * (0.4 + 0.6 * np.clip(r, 0, 1))
    rgb = rgb * (1 - ashmask[..., None]) + np.array(ash)[None, None, :] * ashmask[..., None]
    sparks = (n2 > 0.992).astype(np.float64)
    rgb = rgb + sparks[..., None] * np.array([38.0, 34.0, 30.0])
    # Risse aus der Schuttkachel (dunkle Stellen) noch dunkler
    cracks = np.clip((-detail - 1.2) * 0.6, 0, 1)
    rgb = rgb * (1 - 0.6 * cracks[..., None])
    return np.clip(rgb, 0, 255)


tiles = [
    make((44.0, 40.0, 37.0), (78.0, 74.0, 70.0), 1),      # schwarz (Russ)
    make((50.0, 33.0, 22.0), (72.0, 62.0, 52.0), 2),      # schwarzbraun (verbrannte Erde)
]

cnt_path = os.path.join(TP, "modisland.txt")
lines = open(cnt_path).read().split("\n")
n_ext = int(lines[0])
first = 256 + n_ext
body = [l for l in lines[1:] if l.strip()]
for i, t in enumerate(tiles):
    img = Image.fromarray(t.astype(np.uint8), "RGB").convert("RGBA")
    for sz in (128, 64):
        d = os.path.join(TP, "modisland-%d" % sz)
        os.makedirs(d, exist_ok=True)
        (img if sz == S else img.resize((sz, sz), Image.LANCZOS)).save(os.path.join(d, "tile-%d.png" % (first + i)), optimize=True)
    mean = tuple(int(c) for c in t.reshape(-1, 3).mean(axis=0))
    body.append("%02x%02x%02x" % mean)
open(cnt_path, "w", newline="\n").write("%d\n" % (n_ext + len(tiles)) + "\n".join(body) + "\n")
open(os.path.join(MFD, "crater.txt"), "w", newline="\n").write("%d %d\n" % (first, len(tiles)))
print("Kraterkacheln: %d ab Nr. %d (schwarz, schwarzbraun)" % (len(tiles), first))
