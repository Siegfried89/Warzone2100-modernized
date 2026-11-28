"""tracksanim.py OUT - laufende Ketten (Frage 94 / offen seit 16.11.): die Kettenglieder auf den WZ-Kettenlaufwerken bewegen sich beim Fahren.
WZ zeichnet Ketten starr. Die PIE-Datei kann aber Textur-Animation (Flag 0x4000: Bildzahl, Takt, Versatz je Bild); die Engine waehlt
das Bild nach der gefahrenen Strecke (component.cpp, nur Anzeige). Dafuer:
  - Auf der Laufwerks-Texturseite (page-16-droid-drives + Teamfarben-Maske) entstehen in einer leeren Ecke zwei endlos kachelbare Streifen
    aus den ORIGINAL-Texturen: die Kettenglieder (Spalte x 0-45, ein Glied = 48 Pixel) und das Profil (x 352-378, 16 Pixel).
  - Alle Flaechen der Ketten-/Halbketten-Modelle, die genau diese Bereiche benutzen, zeigen auf den Streifen und bekommen 16 Bilder;
    jedes Bild verschiebt die Glieder um 1/16 Glied. So laufen die Glieder ohne Naht.
tracksanim.py OUT"""
import sys, os, glob, shutil
import numpy as np
from PIL import Image

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
SRC = "/tmp/claude-0/cmp/base/texpages"
PAGE, MASK = "page-16-droid-drives.png", "page-16_tcmask.png"
N = 16                                   # Bilder je Glied
# Bereich (x0, y0, x1, y1) auf der 1024er Seite, Glied-Laenge P (Pixel), Vorlage-Zeile fuer ein sauberes Glied, Ziel-Ecke
REG = [
    dict(name="links", box=(0, 392, 45, 545), P=48, tile_y=416, dst=(740, 284)),
    dict(name="profil", box=(352, 392, 378, 545), P=16, tile_y=394, dst=(800, 284)),
]


def load(name):
    p = os.path.join(TP, name) if os.path.exists(os.path.join(TP, name)) else os.path.join(SRC, name)
    return Image.open(p).convert("RGBA")


page, mask = load(PAGE), load(MASK)
W, H = page.size
assert (W, H) == (1024, 1024) and mask.size == page.size, "Laufwerks-Seite hat eine unerwartete Groesse"
pa, ma = np.array(page), np.array(mask)
bg = pa[600, 700].copy()
for r in REG:
    x0, y0, x1, y1 = r["box"]; P = r["P"]; dx, dy = r["dst"]
    h = (y1 - y0) + P                    # Streifen = Bereich + ein Glied (Platz fuer die Verschiebung)
    tile_p = pa[r["tile_y"]:r["tile_y"] + P, x0:x1]
    tile_m = ma[r["tile_y"]:r["tile_y"] + P, x0:x1]
    # die Ziel-Ecke muss leer sein (Hintergrundfarbe der Seite)
    area = pa[dy:dy + h, dx:dx + (x1 - x0), :3].astype(int)
    assert np.abs(area - bg[:3].astype(int)).sum(axis=2).max() < 8, "Ziel-Ecke fuer %s ist nicht leer" % r["name"]
    for row in range(h):
        k = (row + (y0 - r["tile_y"])) % P   # gleiche Phase wie im Original (Glieder an derselben Stelle)
        pa[dy + row, dx:dx + (x1 - x0)] = tile_p[k]
        ma[dy + row, dx:dx + (x1 - x0)] = tile_m[k]
    r["h"] = h
Image.fromarray(pa).save(os.path.join(TP, PAGE), optimize=True)
Image.fromarray(ma).save(os.path.join(TP, MASK), optimize=True)


def inside(uvs, box):
    x0, y0, x1, y1 = box
    eps = 0.5
    return all(x0 - eps <= u * W <= x1 + eps and y0 - eps <= v * H <= y1 + eps for u, v in uvs)


models = []
for f in sorted(glob.glob(os.path.join(OUT, "components", "prop", "*.pie"))):
    b = os.path.basename(f).lower()
    if not (b.startswith("pr") and ("trk" in b or "htr" in b)):
        continue
    t = open(f, encoding="latin-1").read().replace("\r", "").split("\n")
    if not any(l.startswith("TEXTURE") and PAGE in l for l in t) or not any(l.startswith("PIE 3") for l in t[:2]):
        continue
    i = next(k for k, l in enumerate(t) if l.startswith("POLYGONS"))
    n = int(t[i].split()[1])
    changed = 0
    for k in range(n):
        p = t[i + 1 + k].split()
        flags = int(p[0], 16); c = int(p[1])
        if flags & 0x4000:
            continue
        uv = [(float(p[2 + c + 2 * j]), float(p[3 + c + 2 * j])) for j in range(c)]
        for r in REG:
            if not inside(uv, r["box"]):
                continue
            x0, y0, x1, y1 = r["box"]; dx, dy = r["dst"]
            nuv = []
            for u, v in uv:
                nuv += ["%.6f" % ((u * W - x0 + dx) / W), "%.6f" % ((v * H - y0 + dy) / H)]
            tH = (r["P"] / float(N)) / H
            t[i + 1 + k] = "\t%x %d %s %d %d %.6f %.6f %s" % (flags | 0x4000, c, " ".join(p[2:2 + c]), N, 100, 1.0, tH, " ".join(nuv))
            changed += 1
            break
    if changed:
        open(f, "w", encoding="latin-1", newline="").write("\n".join(t))
        models.append("%s (%d)" % (os.path.basename(f), changed))
print("Laufende Ketten: %d Modelle %s, Streifen %s" % (len(models), ", ".join(models), ", ".join("%s %dx%d" % (r["name"], r["box"][2] - r["box"][0], r["h"]) for r in REG)))
