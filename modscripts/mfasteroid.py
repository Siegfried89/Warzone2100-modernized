"""mfasteroid.py OUT - Orbit-Inseln aus den echten Metal-Fatigue-Asteroiden (Wunsch 16.11. 22:58: "Ich habe von Anfang an gesagt:
nutz doch die MF-Modelle!").
In MF ist der Orbit keine Kachelkarte: dort schweben 3D-Asteroiden (Klasse CAsteroid, 401 Stueck in den 60 Karten), oben eine flache
Metallplattform, darunter ein nach unten spitz zulaufender Felskoerper; tief darunter die verschwommene Oberflaeche.
Die drei Asteroiden-Modelle stehen in misc.tbd (Objekte 109, 110, 111).
Hier:
  1. die drei Modelle als PIE (structs/mfasteroid0..2.pie, Textur page-470-mfasteroid.png), Ursprung = Mitte der Plattform-Oberkante,
     Masse 4 Welteinheiten je MF-Einheit (wie die anderen MF-Modelle), x = Karten-x, z = -Karten-y;
  2. die Inselformen (mf/islands.txt) = begehbare Felder unter der Plattform (nur Felder, die ganz unter der Platte liegen), je Modell
     4 Drehungen x 3 Groessen; dazu mf/islandmodels.txt (Modell, Drehung, Massstab, Ursprung in Feldern) - die Engine setzt die Formen
     wie bisher zufaellig auf die Orbit-Karte und zeichnet das Modell darunter;
  3. eine Inselkachel aus der Plattform-Textur (graues Metall), damit die Felder unter der Platte gleich aussehen.
Laeuft NACH orbittiles.py.   mfasteroid.py OUT"""
import sys, os, math, json, copy
sys.path.insert(0, "/home/claude/w/mf_src"); sys.path.insert(0, "/home/claude/w")
import numpy as np
from PIL import Image
import tbd, pieout

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs"); MFD = os.path.join(OUT, "mf")
os.makedirs(SD, exist_ok=True); os.makedirs(MFD, exist_ok=True)
U = 4.0                                   # Welteinheiten je MF-Einheit
TILE = 128.0
KEYS = [109, 110, 111]
SCALES = [1.6, 2.2, 3.0]          # Plattform ca. 10 / 13 / 18 Felder breit
PAGE = "page-470-mfasteroid.png"

data, T = tbd.load("/home/claude/w/mf_src/misc.tbd"); O = tbd.objects(data, T); P = tbd.palettes()[7]
pieout.TS = 64

# ---- Plattform je Modell: flache Netze ganz oben
plates = {}
objs = {}
for k in KEYS:
    ob = O[k]
    ztop = max(max(v[2] for v in x["V"]) for x in ob["meshes"])
    flat = [x for x in ob["meshes"] if max(v[2] for v in x["V"]) - min(v[2] for v in x["V"]) < 0.2 and abs(max(v[2] for v in x["V"]) - ztop) < 0.6]
    tris = []
    for x in flat:
        V = x["V"]; I = x["idx"]
        for t in range(0, len(I), 3):
            tris.append([(V[I[t + j]][0], V[I[t + j]][1]) for j in range(3)])
    pts = np.array([p for tr in tris for p in tr])
    cx, cy = (pts[:, 0].min() + pts[:, 0].max()) / 2, (pts[:, 1].min() + pts[:, 1].max()) / 2
    # Modell verschieben: Plattform-Mitte -> Ursprung, Oberkante -> z = 0
    ob2 = copy.deepcopy(ob)
    for x in ob2["meshes"]:
        x["V"] = [(v[0] - cx, v[1] - cy, v[2] - ztop) + tuple(v[3:]) for v in x["V"]]
    objs[k] = ob2
    plates[k] = [[(a - cx, b - cy) for a, b in tr] for tr in tris]
    # groesstes flaches Netz = Plattform-Textur
    big = max(flat, key=lambda x: len(x["V"]))
    plates[k + 1000] = big

im, pos, H = pieout.atlas(objs, P, KEYS)
im.save(os.path.join(TP, PAGE))
for i, k in enumerate(KEYS):
    txt = pieout.pie(objs[k], pos[k], H, PAGE, sc=U, rot=0, center=False)
    open(os.path.join(SD, "mfasteroid%d.pie" % i), "w", encoding="latin-1", newline="").write(txt)


def inside(px, py, tris):
    for (ax, ay), (bx, by), (qx, qy) in tris:
        d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by)
        d2 = (px - qx) * (by - qy) - (bx - qx) * (py - qy)
        d3 = (px - ax) * (qy - ay) - (qx - ax) * (py - ay)
        neg = (d1 < 0) or (d2 < 0) or (d3 < 0)
        pos_ = (d1 > 0) or (d2 > 0) or (d3 > 0)
        if not (neg and pos_):
            return True
    return False


# ---- Inselkachel aus der Plattform-Textur
cnt_path = os.path.join(TP, "modisland.txt")
lines = open(cnt_path).read().split("\n")
n_ext = int(lines[0])
plate_tex = None
big = plates[KEYS[1] + 1000]
a, m = pieout._decode(big, P)
plate_img = Image.fromarray(a).convert("RGB")
new_tile_no = 256 + n_ext                 # Dateiname tile-<Nr>.png
plate_v = n_ext - 2                       # Inselkachel-Nummer (Engine: MOD_TILE_ISLAND0 + v)
for sz in (128, 64):
    d = os.path.join(TP, "modisland-%d" % sz)
    plate_img.resize((sz, sz), Image.BICUBIC).save(os.path.join(d, "tile-%d.png" % new_tile_no), optimize=True)
mean = tuple(int(v) for v in np.asarray(plate_img).reshape(-1, 3).mean(axis=0))
body = [l for l in lines[1:] if l.strip()]
body.append("%02x%02x%02x" % mean)
open(cnt_path, "w", newline="\n").write("%d\n" % (n_ext + 1) + "\n".join(body) + "\n")

# ---- Inselformen
shapes = []
models = []
for i, k in enumerate(KEYS):
    tris = plates[k]
    for s in SCALES:
        f = U * s / TILE                  # MF-Einheiten -> Felder
        for r in range(4):
            th = math.radians(90 * r)
            c, sn = math.cos(th), math.sin(th)
            # Plattform-Umriss in Feldern (gedreht wie in der Engine: Karten-x = x cos - y sin, Karten-y = x sin + y cos)
            P2 = [[((ax * c - ay * sn) * f, (ax * sn + ay * c) * f) for ax, ay in tr] for tr in tris]
            xs = [p[0] for tr in P2 for p in tr]; ys = [p[1] for tr in P2 for p in tr]
            x0, x1, y0, y1 = math.floor(min(xs)), math.ceil(max(xs)), math.floor(min(ys)), math.ceil(max(ys))
            w, h = x1 - x0, y1 - y0
            cells = []
            for yy in range(h):
                row = []
                for xx in range(w):
                    corners = [(x0 + xx + dx, y0 + yy + dy) for dx in (0.04, 0.96) for dy in (0.04, 0.96)]
                    ok = all(inside(px, py, P2) for px, py in corners)
                    row.append(plate_v if ok else -1)
                cells.append(row)
            if sum(v >= 0 for row in cells for v in row) < 4:
                continue
            shapes.append((w, h, cells))
            models.append("mfasteroid%d.pie %d %.3f %.3f %.3f" % (i, r, s * 1.0, -x0, -y0))

out = ["%d" % len(shapes)]
for w, h, cells in shapes:
    out.append("%d %d" % (w, h))
    for row in cells:
        out.append(" ".join(str(v) for v in row))
open(os.path.join(MFD, "islands.txt"), "w", newline="\n").write("\n".join(out) + "\n")
open(os.path.join(MFD, "islandpref.txt"), "w", newline="\n").write("\n".join("1" for _ in shapes) + "\n")
open(os.path.join(MFD, "islandmodels.txt"), "w", newline="\n").write("\n".join(models) + "\n")
print("MF-Asteroiden: 3 Modelle, %d Inselformen (Plattform-Kachel Nr. %d), Seite %s" % (len(shapes), plate_v, PAGE))
