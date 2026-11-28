"""islandtiles.py OUT - exportiert die originalen MF-Inseln (islands_out/) in den Mod:
  texpages/modisland-128/tile-256..N.png (+ -64; 256 = Wolkenmeer, 257 = Inselfels, ab 258 Inselkacheln), texpages/modisland.txt (Anzahl + Radarfarben), mf/islands.txt (Inselformen).
Kachel 256 = Leere (Himmel), 257.. = Inselkacheln (aehnliche Kacheln, mittlere Abweichung < THR, werden zusammengelegt)."""
import sys, os, json
import numpy as np
from PIL import Image
OUT = sys.argv[1]
THR = 8.0
H = os.path.dirname(os.path.abspath(__file__))
isl = json.load(open(os.path.join(H, "islands_out", "islands_raw.json")))
T = np.load(os.path.join(H, "islands_out", "tiles.npy")).astype(np.int16)
n = len(T)
flat = T.reshape(n, -1)
reps = []; rep_of = np.zeros(n, dtype=np.int32)
repmat = np.zeros((0, flat.shape[1]), dtype=np.int16)
buf = []
for i in range(n):
    if buf:
        cur = np.concatenate([repmat, np.array(buf, dtype=np.int16)]) if len(repmat) else np.array(buf, dtype=np.int16)
    else:
        cur = repmat
    if len(cur):
        d = np.abs(cur - flat[i]).mean(axis=1)
        j = int(d.argmin())
        if d[j] < THR:
            rep_of[i] = reps[j]; continue
    reps.append(i); buf.append(flat[i]); rep_of[i] = i
    if len(buf) >= 64:
        repmat = np.concatenate([repmat, np.array(buf, dtype=np.int16)]); buf = []
new_id = {r: k for k, r in enumerate(reps)}
print("Kacheln:", n, "->", len(reps))
def stratosphere(size=128, seed=2610):
    """Wunsch 26: unscharfer Planetenboden (Wueste) fuer die Leere im Orbit - nahtlos kachelbar, kontrastarm, warm (Sand/Rost/Staub), wie die weichen MF-Texturen"""
    rng = np.random.default_rng(seed)
    f = np.zeros((size, size))
    fy = np.fft.fftfreq(size)[:, None]; fx = np.fft.fftfreq(size)[None, :]
    rad = np.sqrt(fx ** 2 + fy ** 2); rad[0, 0] = 1.0
    for beta, w in ((1.8, 1.0), (1.4, 0.6), (1.0, 0.25)):          # mittlere Flecken + feiner + leise Koernung (kein Muster in Kachelgroesse)
        spec = np.fft.fft2(rng.standard_normal((size, size))) / (rad ** beta)
        spec[rad < 3.0 / size] = 0                                   # nichts Groesseres als ~1/3 Kachel: sonst sieht man das Raster
        spec[0, 0] = 0
        g = np.real(np.fft.ifft2(spec)); g = (g - g.mean()) / (g.std() + 1e-9)
        f += w * g
    f = (f - f.min()) / (f.max() - f.min())
    f = np.clip((f - 0.5) * 0.85 + 0.5, 0, 1)
    pal = np.array([(112, 78, 54), (150, 102, 66), (186, 138, 90), (214, 176, 124), (228, 200, 154)], float)
    x = f * (len(pal) - 1); i0 = np.clip(x.astype(int), 0, len(pal) - 2); t = (x - i0)[..., None]
    col = pal[i0] * (1 - t) + pal[i0 + 1] * t
    haze = np.array((172, 128, 92), float)                          # Dunstschleier: weniger Kontrast, wie aus grosser Hoehe
    col = col * 0.62 + haze * 0.38
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))
def fractal(size, seed, betas, cut=3.0):
    """nahtlos kachelbares Rauschen 0..1 (FFT)"""
    rng = np.random.default_rng(seed)
    f = np.zeros((size, size))
    fy = np.fft.fftfreq(size)[:, None]; fx = np.fft.fftfreq(size)[None, :]
    rad = np.sqrt(fx ** 2 + fy ** 2); rad[0, 0] = 1.0
    for beta, w in betas:
        spec = np.fft.fft2(rng.standard_normal((size, size))) / (rad ** beta)
        spec[rad < cut / size] = 0
        spec[0, 0] = 0
        g = np.real(np.fft.ifft2(spec)); g = (g - g.mean()) / (g.std() + 1e-9)
        f += w * g
    return (f - f.min()) / (f.max() - f.min())


def cloud_sea(size=128, seed=1806):
    """Wunsch 16.11. 18:06 (Orbit wie MF): unter den Inseln ein Wolkenmeer - weiss-blaue, weiche Haufenwolken von oben, nahtlos kachelbar"""
    f = fractal(size, seed, ((2.2, 1.0), (1.7, 0.35), (1.3, 0.08)), cut=2.0)
    puff = np.clip((f - 0.30) / 0.38, 0, 1)
    puff = puff * puff * (3 - 2 * puff)                                   # weiche Wolkenraender
    # Schattierung: Licht von oben links -> Wolken oben hell, unten leicht grau-blau
    sh = np.roll(f, 2, axis=0) - f
    sky = np.array((150, 160, 206), float)                                # helles Blaulila zwischen den Wolken
    cloud = np.array((236, 240, 250), float)
    shade = np.array((176, 184, 214), float)
    col = sky[None, None, :] * (1 - puff[..., None]) + cloud[None, None, :] * puff[..., None]
    col = col + (shade - cloud)[None, None, :] * np.clip(sh * 6.0, 0, 1)[..., None] * puff[..., None]
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))


def rock_side(size=128, seed=2571):
    """Gestein der Inselunterseite (wie MF: braun-grauer Fels mit dunklen Rissen und helleren Flecken), nahtlos kachelbar"""
    f = fractal(size, seed, ((1.7, 1.0), (1.3, 0.45), (1.0, 0.12)), cut=1.5)
    g = fractal(size, seed + 1, ((2.2, 1.0),), cut=1.0)
    c = fractal(size, seed + 2, ((1.9, 1.0), (1.4, 0.3)), cut=2.0)
    cracks = np.clip(1.0 - np.abs(c - 0.5) * 26.0, 0, 1) * 0.5        # duenne dunkle Risslinien
    base = np.array((118, 98, 78), float); grey = np.array((132, 128, 122), float); dark = np.array((62, 50, 40), float)
    col = base[None, None, :] * (1 - g[..., None]) + grey[None, None, :] * g[..., None]
    col = col * (0.72 + 0.5 * f[..., None])
    col = col * (1 - cracks[..., None]) + dark[None, None, :] * cracks[..., None]
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))


# ---------------------------------------------------------------------------------------------------------------------
# Wunsch 16.11. 20:56 (MF-Bilder des Nutzers): unter den Inseln wie in MF der verschwommene Planetenboden - fuer Wuestenkarten
# unsere Wuestentextur, sonst die Bodenkacheln des jeweiligen Tilesets; Inselsockel aus fleckigem MF-Gestein je Tileset.
# ---------------------------------------------------------------------------------------------------------------------
CMP = "/tmp/claude-0/cmp/base"
FLOOR_SETS = {   # Tileset -> (Kachelordner, Bodenarten-Datei, Decal-Datei, erlaubte Bodenarten)
    "arizona": ("tertilesc1hw-128", "arizonaground.txt", "arizonadecals.txt", {"a_red", "a_yellow", "a_sand", "a_mud"}),
    "urban": ("tertilesc2hw-128", "urbanground.txt", "urbandecals.txt", {"u_gray", "u_blue", "u_stone", "u_brown", "u_dark"}),
    "rockies": ("tertilesc3hw-128", "rockieground.txt", "rockiedecals.txt", {"r_grass", "r_brown", "r_rock", "r_snowgrass", "r_snowrock"}),
}


def plain_tiles(name):
    folder, gfile, dfile, allowed = FLOOR_SETS[name]
    g = open(os.path.join(CMP, "tileset", gfile)).read().split()
    rows = [r.split(",") for r in g[1:]]
    dec = set(int(v) for v in open(os.path.join(CMP, "tileset", dfile)).read().split()[1:] if v.strip().isdigit())
    out = []
    for i, r in enumerate(rows):
        if i in dec or len(r) != 4 or not all(c in allowed for c in r):
            continue
        fp = os.path.join(CMP, "texpages", folder, "tile-%02d.png" % i)
        if os.path.exists(fp):
            a = np.asarray(Image.open(fp).convert("RGB").resize((64, 64), Image.LANCZOS)).astype(float)
            br = a.sum(axis=2) / 3.0
            ring = np.concatenate([br[:3].ravel(), br[-3:].ravel(), br[:, :3].ravel(), br[:, -3:].ravel()])
            core = br[16:48, 16:48]
            # Sonderkacheln weglassen: schwarzer Rand, oder Mitte viel heller/dunkler als der Rand (Schneefleck, Loch)
            if (ring < 22).mean() > 0.3 or abs(core.mean() - ring.mean()) > 45:
                continue
            out.append(a)
    return out


def wrap_blur(a, sigma):
    """Gauss-Weichzeichner mit Umlauf (nahtlos kachelbar)"""
    h, w = a.shape[:2]
    fy = np.fft.fftfreq(h)[:, None]; fx = np.fft.fftfreq(w)[None, :]
    k = np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx ** 2 + fy ** 2))
    return np.stack([np.real(np.fft.ifft2(np.fft.fft2(a[..., c]) * k)) for c in range(a.shape[2])], axis=-1)


def planet_floor(name, seed):
    """verschwommener Planetenboden wie in MF: Mosaik aus Bodenkacheln des Tilesets (in Gruppen, wie Gelaendeflaechen), stark weichgezeichnet"""
    rng = np.random.default_rng(seed)
    tiles = plain_tiles(name)
    print("Orbit-Boden", name, len(tiles), "Kacheln")
    N = 8
    img = np.zeros((N * 64, N * 64, 3))
    for by in range(0, N, 2):
        for bx in range(0, N, 2):
            t = tiles[rng.integers(len(tiles))]
            for dy in range(2):
                for dx in range(2):
                    tt = t if rng.random() < 0.7 else tiles[rng.integers(len(tiles))]
                    img[(by + dy) * 64:(by + dy + 1) * 64, (bx + dx) * 64:(bx + dx + 1) * 64] = np.rot90(tt, rng.integers(4))
    img = wrap_blur(img, 6.5)
    m = img.reshape(-1, 3).mean(axis=0)
    img = m + (img - m) * 1.15             # nach dem Weichzeichnen etwas Kontrast zurueck (Flaechen bleiben erkennbar)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((256, 256), Image.LANCZOS)


def mf_rock(seed, ramp, speck, pit):
    """Sockelgestein wie in MF: fleckiger Fels mit farbigen Sprenkeln und kleinen runden Loechern, nahtlos kachelbar"""
    size = 256
    rng = np.random.default_rng(seed)
    f = fractal(size, seed, ((1.6, 1.0), (1.2, 0.5), (0.9, 0.18)), cut=2.0)
    ramp = np.array(ramp, float)
    x = f * (len(ramp) - 1); i0 = np.clip(x.astype(int), 0, len(ramp) - 2); t = (x - i0)[..., None]
    col = ramp[i0] * (1 - t) + ramp[i0 + 1] * t
    sp = fractal(size, seed + 7, ((0.6, 1.0),), cut=8.0)        # feine Sprenkel
    sm = np.clip((sp - 0.60) * 5.0, 0, 1)[..., None] * 0.8
    sp2 = fractal(size, seed + 11, ((0.5, 1.0),), cut=10.0)       # zweite Sprenkelfarbe: helle Koerner
    sm2 = np.clip((sp2 - 0.70) * 6.0, 0, 1)[..., None] * 0.6
    col = col * (1 - sm2) + ramp[-1] * sm2
    col = col * (1 - sm) + np.array(speck, float) * sm
    yy, xx = np.mgrid[0:size, 0:size]
    for _ in range(26):                                           # wenige kleine Loecher mit hellem Rand (wie im MF-Bild)
        cx, cy = rng.uniform(0, size, 2); r = rng.uniform(1.6, 3.6)
        dx = (xx - cx + size / 2) % size - size / 2; dy = (yy - cy + size / 2) % size - size / 2
        d = np.sqrt(dx * dx + dy * dy)
        hole = np.clip(1.0 - (d - r * 0.55) / (r * 0.35), 0, 1)[..., None]
        rim = np.clip(1.0 - np.abs(d - r) / 1.2, 0, 1)[..., None] * 0.35
        col = col * (1 - hole * 0.75) + np.array(pit, float) * hole * 0.75
        col = col + (255 - col) * rim * 0.5
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))


FLOORS = {k: planet_floor(k, 5600 + i) for i, k in enumerate(("arizona", "urban", "rockies"))}
ROCKS = {
    "arizona": mf_rock(2571, [(78, 58, 40), (128, 96, 64), (176, 140, 98), (214, 186, 140)], (112, 118, 128), (40, 28, 20)),
    "urban": mf_rock(2572, [(62, 56, 52), (112, 98, 80), (158, 140, 112), (198, 186, 160)], (92, 116, 170), (30, 30, 36)),
    "rockies": mf_rock(2573, [(46, 58, 40), (82, 100, 68), (128, 142, 104), (176, 184, 160)], (196, 200, 190), (26, 32, 24)),
}
STRATO = FLOORS["arizona"]
ROCK = ROCKS["arizona"]
STRATO_MEAN = tuple(int(v) for v in np.asarray(STRATO).reshape(-1, 3).mean(axis=0))
ROCK_MEAN = tuple(int(v) for v in np.asarray(ROCK).reshape(-1, 3).mean(axis=0))
for sz in (128, 64):
    d = os.path.join(OUT, "texpages", "modisland-%d" % sz); os.makedirs(d, exist_ok=True)
    for ts in ("arizona", "urban", "rockies"):
        suf = "" if ts == "arizona" else "-" + ts
        FLOORS[ts].resize((sz, sz), Image.LANCZOS).save(os.path.join(d, "tile-256%s.png" % suf), optimize=True)
        ROCKS[ts].resize((sz, sz), Image.LANCZOS).save(os.path.join(d, "tile-257%s.png" % suf), optimize=True)
    for k, r in enumerate(reps):
        Image.fromarray(T[r].astype(np.uint8)).resize((sz, sz), Image.BICUBIC).quantize(colors=256, dither=Image.Dither.NONE).save(os.path.join(d, "tile-%d.png" % (258 + k)), optimize=True)


def island_preferred(it):
    """Wunsch 16.11. 20:56: Inseln wie in den MF-Bildern - graue/blaue Plattformen (keine braunen Erdbrocken), kompakt, ohne Loecher"""
    ids = [t for row in it["tiles"] for t in row if t >= 0]
    px = T[ids].reshape(-1, 3).astype(float)
    px = px[px.sum(axis=1) > 120]
    if len(px) == 0:
        return False
    r, g, b = px.mean(axis=0)
    if r > b + 14:                       # braun/sandfarben
        return False
    if it["cells"] / float(it["w"] * it["h"]) < 0.45:
        return False
    w, h = it["w"], it["h"]
    void = [[it["tiles"][y][x] < 0 for x in range(w)] for y in range(h)]
    seen = [[False] * w for _ in range(h)]
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if x < 0 or y < 0 or x >= w or y >= h or seen[y][x] or not void[y][x]:
            continue
        seen[y][x] = True
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    return not any(void[y][x] and not seen[y][x] for y in range(h) for x in range(w))


rad = ["%02x%02x%02x" % STRATO_MEAN, "%02x%02x%02x" % ROCK_MEAN] + ["%02x%02x%02x" % tuple(int(v) for v in T[r].reshape(-1, 3).mean(axis=0)) for r in reps]
open(os.path.join(OUT, "texpages", "modisland.txt"), "w", newline="\n").write("%d\n" % (len(rad)) + "\n".join(rad) + "\n")
os.makedirs(os.path.join(OUT, "mf"), exist_ok=True)
lines = ["%d" % len(isl)]
for it in isl:
    lines.append("%d %d" % (it["w"], it["h"]))
    for row in it["tiles"]:
        lines.append(" ".join(str(-1 if v < 0 else new_id[rep_of[v]]) for v in row))
open(os.path.join(OUT, "mf", "islands.txt"), "w", newline="\n").write("\n".join(lines) + "\n")
pref = [1 if island_preferred(it) else 0 for it in isl]
open(os.path.join(OUT, "mf", "islandpref.txt"), "w", newline="\n").write("\n".join(str(v) for v in pref) + "\n")
print("bevorzugte Inseln (graue/blaue Plattformen):", sum(pref))
print("Inseln:", len(isl))
