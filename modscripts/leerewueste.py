"""leerewueste.py [AUSGABE] - (Wunsch 24.11. 15:33) "Bitte um eine kleine bis mittelgrosse KOMPLETT leere Wuestenmap, mit der ich gut und
sauber Layouts bauen und zeigen kann."
2 Spieler, 96 x 96 Kacheln, Arizona. Vollkommen eben (eine Hoehe), keine Objekte, keine Gebaeude, keine Oelquellen - nur je Spieler vier
Bau-Lkw am Startplatz (ohne sie koennte man nichts bauen). Boden: reine Sandkacheln (die Engine blendet sie weich), in grossen ruhigen
Flaechen heller Sand / gelber Duenensand, damit Layouts gut zu sehen sind. Schreibt <AUSGABE>/2c-LeereWueste.wz."""
import os, sys, json, struct, zipfile, shutil
import numpy as np

OUTDIR = sys.argv[1] if len(sys.argv) > 1 else "/home/claude/w/maps_out"
W = H = 96
NAME = "2c-LeereWueste"
HEIGHT = 64                       # eine Hoehe ueberall (nicht 0: Graeben und Krater koennen absenken)
rng = np.random.RandomState(2411)
TTP = "/tmp/claude-0/cmp/base/wrf/cam1/cam1a/ttypes.ttp"
ROT = lambda r: (r & 3) << 12
XF = 0x8000


def vnoise(scale, seed):
    r = np.random.RandomState(seed)
    n = max(2, int(max(W, H) / scale) + 3)
    g = r.rand(n, n)
    ys = np.linspace(0, (H - 1) / scale, H) + 0.5; xs = np.linspace(0, (W - 1) / scale, W) + 0.5
    y0 = ys.astype(int); x0 = xs.astype(int); fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    a = g[np.ix_(y0, x0)]; b = g[np.ix_(y0, x0 + 1)]; c = g[np.ix_(y0 + 1, x0)]; d = g[np.ix_(y0 + 1, x0 + 1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


n = 0.7 * vnoise(28, 1) + 0.3 * vnoise(11, 2)
tex = np.zeros((H, W), dtype=np.int32)
for y in range(H):
    for x in range(W):
        lst = [12] if n[y, x] < 0.52 else [9, 11]      # heller Sand / gelber Duenensand (reine Bodenkacheln)
        tex[y, x] = int(lst[rng.randint(len(lst))]) | ROT(rng.randint(4)) | (XF if rng.rand() < 0.5 else 0)

P = [(24, 48), (72, 48)]
os.makedirs(OUTDIR, exist_ok=True)
D = os.path.join(OUTDIR, "leerewueste"); shutil.rmtree(D, ignore_errors=True)
MAPDIR = os.path.join(D, "multiplay", "maps", NAME)
os.makedirs(MAPDIR, exist_ok=True)
with open(os.path.join(MAPDIR, "game.map"), "wb") as f:
    f.write(b"map " + struct.pack("<III", 10, W, H))
    for y in range(H):
        for x in range(W):
            f.write(struct.pack("<HB", int(tex[y, x]) & 0xFFFF, HEIGHT))
    f.write(struct.pack("<II", 1, 0))
shutil.copy(TTP, os.path.join(MAPDIR, "ttypes.ttp"))
json.dump({}, open(os.path.join(MAPDIR, "feature.json"), "w"))
json.dump({}, open(os.path.join(MAPDIR, "struct.json"), "w"))
dj = {}; did = 1
for p_, (px, py) in enumerate(P):
    for k in range(4):
        ox = (k % 2) * 2 - 1; oy = (k // 2) * 2 - 1
        dj["droid_%04d" % did] = {"id": did, "position": [int((px + ox) * 128 + 64), int((py + oy) * 128 + 64), 0], "rotation": [0, 0, 0],
                                  "startpos": p_, "template": "ConstructorDroid"}
        did += 1
json.dump(dj, open(os.path.join(MAPDIR, "droid.json"), "w"), indent=1)
with open(os.path.join(D, "multiplay", "maps", NAME + ".gam"), "wb") as f:
    f.write(b"game" + struct.pack("<II", 8, 0) + struct.pack("<I", 2) + struct.pack("<IIII", 0, 0, W, H) + b"\0" * 20)
open(os.path.join(D, "Sk-LeereWueste-T1.addon.lev"), "w", newline="\r\n").write(
    '// Leere Wueste (Mod): ebene, leere Wuestenkarte zum Bauen und Zeigen von Layouts\nlevel   Sk-LeereWueste-T1\nplayers 2\ntype    14\n'
    'dataset MULTI_CAM_1\ngame    "multiplay/maps/%s.gam"\n' % NAME)
zp = os.path.join(OUTDIR, NAME + ".wz")
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
    for root, _d, files in os.walk(D):
        for fn in sorted(files):
            p = os.path.join(root, fn); z.write(p, os.path.relpath(p, D))
print("Karte %s %dx%d, eben (Hoehe %d), leer, je Spieler 4 Bau-Lkw -> %s (%d KB)" % (NAME, W, H, HEIGHT, zp, os.path.getsize(zp) // 1024))

# Vorschau
try:
    from PIL import Image
    TD = "/home/claude/w/tex/texpages/tertilesc1hw-128/"
    cache = {}
    SC = 6
    im = Image.new("RGB", (W * SC, H * SC))
    for y in range(H):
        for x in range(W):
            t = int(tex[y, x]) & 0x1FF
            if t not in cache:
                p = TD + "tile-%02d.png" % t
                cache[t] = Image.open(p).convert("RGB").resize((SC, SC)) if os.path.exists(p) else Image.new("RGB", (SC, SC), (200, 170, 120))
            im.paste(cache[t], (x * SC, y * SC))
    im.save(os.path.join(OUTDIR, "leerewueste_vorschau.png"))
except Exception as e:
    print("Vorschau:", e)
