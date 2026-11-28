"""nukecloud.py OUT - Wunsch 18.11. 20:46: "... Und der Atompilz (der einige Zeit anhalten soll)".
Der Atompilz war nur aus einzelnen Rauchballen der Effekte - jetzt zusaetzlich ein fester Pilz aus drei Modellen, den die Engine (modicbm)
wachsen laesst, gluehend einfaerbt, langsam dreht und nach gut einer Minute ausblendet:
 - effects/modnukecloud_stem.pie  Stamm (100 hoch, unten ~20 breit, oben breiter), wulstig
 - effects/modnukecloud_cap.pie   Kappe (Radius 100, ~70 hoch) mit eingerollter Unterseite wie beim echten Atompilz
 - effects/modnukecloud_ring.pie  flacher Staubring am Boden
Textur page-1370-nukecloud.png aus den Rauchbildern der WZ-Effekte (page-18-fx, Reihe der grauen Rauchballen) dicht uebereinander gelegt.
Laeuft NACH nukesilo.py.   nukecloud.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
EF = os.path.join(OUT, "effects"); TP = os.path.join(OUT, "texpages")
os.makedirs(EF, exist_ok=True); os.makedirs(TP, exist_ok=True)
PAGE = "page-1370-nukecloud.png"   # (eigene Seitennummer: 1349 ist der Krater mit Teamfarben-Maske)
rng = np.random.default_rng(1349)

# ---------------------------------------------------------------- Textur aus den WZ-Rauchbildern
src = None
for d in (TP, "/tmp/claude-0/cmp/base/texpages"):
    if os.path.exists(os.path.join(d, "page-18-fx.png")):
        src = Image.open(os.path.join(d, "page-18-fx.png")).convert("RGBA"); break
assert src is not None, "page-18-fx.png fehlt"
sw = src.size[0] / 256.0
puffs = [src.crop((int(k * 32 * sw), int(171 * sw), int((k + 1) * 32 * sw), int(199 * sw))) for k in range(8)]
S = 256
acc = np.zeros((S, S, 3), np.float32); wsum = np.zeros((S, S), np.float32)
base = np.full((S, S, 3), 150.0, np.float32)
for _ in range(900):
    p = puffs[rng.integers(0, 8)]
    sc = rng.uniform(1.2, 2.6)
    q = p.resize((max(4, int(32 * sc)), max(4, int(28 * sc))), Image.BILINEAR).rotate(rng.uniform(0, 360), expand=True)
    a = np.asarray(q).astype(np.float32)
    h, w = a.shape[:2]
    x0, y0 = rng.integers(-w // 2, S - w // 2), rng.integers(-h // 2, S - h // 2)
    for ox in (0, S, -S):                       # waagerecht kachelbar (rundherum um den Pilz)
        xs, ys = x0 + ox, y0
        sx0, sy0 = max(0, -xs), max(0, -ys); dx0, dy0 = max(0, xs), max(0, ys)
        ww, hh = min(w - sx0, S - dx0), min(h - sy0, S - dy0)
        if ww <= 0 or hh <= 0:
            continue
        al = a[sy0:sy0 + hh, sx0:sx0 + ww, 3:4] / 255.0
        acc[dy0:dy0 + hh, dx0:dx0 + ww] = acc[dy0:dy0 + hh, dx0:dx0 + ww] * (1 - al) + a[sy0:sy0 + hh, sx0:sx0 + ww, :3] * al
        wsum[dy0:dy0 + hh, dx0:dx0 + ww] = np.maximum(wsum[dy0:dy0 + hh, dx0:dx0 + ww], al[..., 0])
lum = acc.mean(-1, keepdims=True)
tex = np.clip(base * (1 - wsum[..., None]) + acc * wsum[..., None], 0, 255)
# auf hellen, kraeftigen Rauch strecken (die Engine faerbt ihn ein)
t = tex.mean(-1, keepdims=True); t = (t - t.min()) / max(1e-3, t.max() - t.min())
tex = np.clip(110 + 145 * t, 0, 255) * np.ones((1, 1, 3))
alpha = np.clip(150 + 105 * wsum, 0, 255)
Image.fromarray(np.dstack([tex, alpha]).astype(np.uint8), "RGBA").save(os.path.join(TP, PAGE))

# ---------------------------------------------------------------- Modelle (Drehkoerper mit Wuelsten)
def revolve(profile, n=20, lump=0.08, seed=0, v0=0.0, v1=1.0):
    r = np.random.default_rng(seed)
    pts, tris = [], []
    m = len(profile)
    noise = r.uniform(-1, 1, (m, n))
    for i, (rad, y) in enumerate(profile):
        for k in range(n + 1):
            a = 2 * math.pi * k / n
            kk = k % n
            f = 1.0 + lump * noise[i, kk] if rad > 0 else 1.0
            pts.append((rad * f * math.cos(a), y + lump * 6.0 * noise[i, (kk + 3) % n], rad * f * math.sin(a)))
    uv = lambda i, k: (min(0.999, max(0.001, k / n)), min(0.999, max(0.001, v0 + (v1 - v0) * i / (m - 1))))
    for i in range(m - 1):
        for k in range(n):
            a_, b_ = i * (n + 1) + k, i * (n + 1) + k + 1
            c_, d_ = (i + 1) * (n + 1) + k + 1, (i + 1) * (n + 1) + k
            tris.append(((a_, b_, c_), (uv(i, k), uv(i, k + 1), uv(i + 1, k + 1))))
            tris.append(((a_, c_, d_), (uv(i, k), uv(i + 1, k + 1), uv(i + 1, k))))
    # Aussenseite nach aussen: Dreiecke so drehen, dass die Normale vom Rotationsachse weg zeigt (bzw. nach oben bei waagerechten Teilen)
    P = np.array(pts)
    out = []
    for (a_, b_, c_), uvs in tris:
        nrm = np.cross(P[b_] - P[a_], P[c_] - P[a_])
        ctr = (P[a_] + P[b_] + P[c_]) / 3
        ref = np.array([ctr[0], 0.0, ctr[2]])
        if np.linalg.norm(ref) < 1e-6:
            ref = np.array([0.0, 1.0, 0.0])
        if np.dot(nrm, ref) < 0:
            out.append(((a_, c_, b_), (uvs[0], uvs[2], uvs[1])))
        else:
            out.append(((a_, b_, c_), uvs))
    return P, out


def write(path, P, tris):
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    o += ["\t%.3f %.3f %.3f" % tuple(p) for p in P]
    o.append("POLYGONS %d" % len(tris))
    for (a, b, c), uv in tris:
        o.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % u for u in uv)))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")


stem = [(20 + 4 * math.sin(i * 1.7) - 5 * math.sin(math.pi * i / 10 * 0.9) + 16 * (i / 10) ** 3, 100 * i / 10) for i in range(11)]
P, T = revolve(stem, n=18, lump=0.10, seed=1)
write(os.path.join(EF, "modnukecloud_stem.pie"), P, T)
cap = [(0.0, 72), (30, 70), (58, 64), (82, 52), (98, 34), (100, 18), (92, 6), (76, 0), (58, 2), (42, 9), (30, 16), (24, 12)]
P, T = revolve(cap, n=24, lump=0.09, seed=2)
write(os.path.join(EF, "modnukecloud_cap.pie"), P, T)
ring = [(36, 0), (52, 10), (72, 14), (92, 9), (106, 3), (112, 0)]
P, T = revolve(ring, n=28, lump=0.12, seed=3)
write(os.path.join(EF, "modnukecloud_ring.pie"), P, T)
print("Atompilz-Modelle: Stamm, Kappe, Staubring (Textur %s aus den WZ-Rauchbildern)" % PAGE)
