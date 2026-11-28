"""concretetiles.py OUT - Wunsch 16.11. 23:30: "Der Flugkontrollturm sollte auf einer Betonkachel stehen, nicht auf blanker Erde.
Der Beton geht ganz wenig und weich auf das angrenzende Feld ueber." - ebenso Kran, Fabrik, Kraftwerk, Raffinerie.
Die Engine (modconcrete) legt beim Aufbau des Gelaendes unter diese Gebaeude eine volle Betonkachel und auf die Nachbarfelder eine
Randkachel; diese Zusatzkacheln entstehen hier:
  - Kachel 0: voller Beton (WZ-Betonplatten, Arizona-Kachel 22, leicht aufgehellt, damit er von der Erde absticht),
  - Kacheln 1..46: Randformen fuer jede Kombination aus Kanten (N/O/S/W) und freien Ecken: Beton am gemeinsamen Rand,
    nach ca. einem Fuenftel Feld weich auslaufend (mit leicht unregelmaessiger Kante), sonst durchsichtig.
Angehaengt an die Zusatzkacheln (texpages/modisland.txt, modisland-128/-64); mf/concrete.txt = erste Kachelnummer + Anzahl.
Laeuft NACH mfasteroid.py.   concretetiles.py OUT"""
import sys, os
import numpy as np
from PIL import Image

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); MFD = os.path.join(OUT, "mf")
os.makedirs(MFD, exist_ok=True)
SRC = "/home/claude/w/tex/texpages/tertilesc1hw-128/tile-22.png"
S = 128
FADE = 0.21          # Breite des Uebergangs (Anteil eines Feldes)


def canonical(m):
    e = m & 15
    c = 0
    if (m & 16) and not (e & (1 | 2)): c |= 16
    if (m & 32) and not (e & (4 | 2)): c |= 32
    if (m & 64) and not (e & (4 | 8)): c |= 64
    if (m & 128) and not (e & (1 | 8)): c |= 128
    return e | c


src = np.asarray(Image.open(SRC).convert("RGB").resize((S, S), Image.BICUBIC), float)
# etwas heller/kuehler als die Kartenkachel, damit der Fundamentbeton auf dunkler Erde klar erkennbar ist
conc = np.clip(src * 1.08 + 6.0, 0, 255)

yy, xx = np.mgrid[0:S, 0:S].astype(float)
u = (xx + 0.5) / S; v = (yy + 0.5) / S
rng = np.random.default_rng(22)
# weiche Unregelmaessigkeit der Kante (deterministisch, kachelbar entlang der Kante: Sinus-Summe)
def wobble(t, seed):
    r = np.random.default_rng(seed)
    w = np.zeros_like(t)
    for k, amp in ((2, 0.022), (5, 0.012), (11, 0.006)):
        w += amp * np.sin(2 * np.pi * (k * t + r.random()))
    return w


def edge_alpha(d):
    """d = Abstand vom Betonrand (0 = Rand) in Feldern -> Deckkraft"""
    x = np.clip(d / FADE, 0, 1)
    return (1 - x) ** 2 * (1 + 2 * x) * (1 - x * 0.0)   # weiche Kurve (smoothstep rueckwaerts)


def tile_alpha(m):
    a = np.zeros((S, S))
    if m & 1: a = np.maximum(a, edge_alpha(v + wobble(u, 1)))            # Nord: Beton oben
    if m & 2: a = np.maximum(a, edge_alpha(1 - u + wobble(v, 2)))        # Ost: rechts
    if m & 4: a = np.maximum(a, edge_alpha(1 - v + wobble(u, 3)))        # Sued: unten
    if m & 8: a = np.maximum(a, edge_alpha(u + wobble(v, 4)))            # West: links
    if m & 16: a = np.maximum(a, edge_alpha(np.hypot(1 - u, v)))          # Ecke NO
    if m & 32: a = np.maximum(a, edge_alpha(np.hypot(1 - u, 1 - v)))      # Ecke SO
    if m & 64: a = np.maximum(a, edge_alpha(np.hypot(u, 1 - v)))          # Ecke SW
    if m & 128: a = np.maximum(a, edge_alpha(np.hypot(u, v)))             # Ecke NW
    return np.clip(a, 0, 1)


cnt_path = os.path.join(TP, "modisland.txt")
lines = open(cnt_path).read().split("\n")
n_ext = int(lines[0])
first = 256 + n_ext
body = [l for l in lines[1:] if l.strip()]

tiles = [np.dstack([conc, np.full((S, S), 255.0)])]
for m in range(1, 256):
    if canonical(m) == m:
        a = tile_alpha(m)
        # leichte Verschmutzung zum Rand hin (Beton wird zur Erde hin dunkler)
        rgb = conc * (0.86 + 0.14 * a[..., None])
        tiles.append(np.dstack([rgb, a * 255.0]))
assert len(tiles) == 47, len(tiles)

mean = tuple(int(c) for c in conc.reshape(-1, 3).mean(axis=0))
for i, t in enumerate(tiles):
    img = Image.fromarray(np.clip(t, 0, 255).astype(np.uint8), "RGBA")
    for sz in (128, 64):
        d = os.path.join(TP, "modisland-%d" % sz)
        (img if sz == S else img.resize((sz, sz), Image.LANCZOS)).save(os.path.join(d, "tile-%d.png" % (first + i)), optimize=True)
    body.append("%02x%02x%02x" % mean)
open(cnt_path, "w", newline="\n").write("%d\n" % (n_ext + len(tiles)) + "\n".join(body) + "\n")
open(os.path.join(MFD, "concrete.txt"), "w", newline="\n").write("%d %d\n" % (first, len(tiles)))
print("Betonkacheln: %d ab Nr. %d (voller Beton + 46 Randformen, Uebergang %.0f %% eines Feldes)" % (len(tiles), first, FADE * 100))
