"""craterdecal.py OUT - Wunsch 18.11. 13:04: "Die Kratergroesse ist viel zu gross. Maximal ein Viertel Tile, genau in der Mitte der Tiles.
Der Rand nicht scharf abgeschnitten, sondern genauso weich wie beim Beton. Unsere Erdhaufen dort erscheinen lassen. Erde, die durch die Luft
fliegt (senkrecht nach oben). Etwas weniger Rauch. Die veraenderte Textur soll nicht zu stark aufploppen, aber auch nicht langsam kommen."
 - texpages/page-1349-crater.png: verbrannter, dunkler Kraterboden mit weich auslaufendem Rand (Alpha), 256 x 256
 - effects/modcraterdecal.pie: Kraterfleck als flacher Trichter (Mitte tiefer, folgt der Gelaendemulde des Kraters; halbe Breite 34 =
   etwa ein Viertel der Kachelflaeche); die Engine (modterrain::craterDecals) legt ihn genau in die Kachelmitte und blendet ihn in 0,2 s ein
 - effects/moddirtclod.pie: kleiner Erdbrocken (fliegt beim Einschlag senkrecht hoch, Engine-Effekt GRAVITON_TYPE_DIRT)
Laeuft NACH craterpile.py (nutzt die Erdtextur aus trenchtex).   craterdecal.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trenchtex as TX

OUT = sys.argv[1]
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
PAGE = "page-1349-crater.png"
N = 256
rng = np.random.default_rng(1349)

# ---------------------------------------------------------------- Textur
# (Wunsch 22.11. 16:30 "Krater von Geschossen doppelt so gross machen und mit diesen Texturen versehen - wie immer ueberall weich an den
# Raendern auslaufen lassen"): die Krater-Kachel des Arizona-Satzes (tile-55: dunkler Trichter mit rostrotem Auswurfring) statt des
# selbst erzeugten Flecks - hochskaliert und geglaettet, Rand weich ausgeblendet (kein ausgefranster, harter Kachelrand)
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
cx = cy = (N - 1) / 2.0
r = np.hypot(xx - cx, yy - cy) / (N / 2.0)                      # 0 Mitte .. 1 Rand
TILE = "/home/claude/w/tex/texpages/tertilesc1hw-128/tile-55.png"
src = Image.open(TILE).convert("RGBA").resize((N, N), Image.BICUBIC)
from PIL import ImageFilter
src = src.filter(ImageFilter.GaussianBlur(0.8))
arr = np.asarray(src, np.float32)
col = arr[..., :3]
a0 = arr[..., 3] / 255.0
# Kachel-Alpha weich (ausgefranste Kante glaetten) und dazu ein radialer Verlauf ab 58 % des Halbmessers bis zum Rand
a_soft = np.asarray(Image.fromarray((a0 * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(5.0)), np.float32) / 255.0
fall = np.clip((0.97 - r) / 0.39, 0, 1)
fall = fall * fall * (3 - 2 * fall)
a = np.clip(a_soft * 1.15, 0, 1) * fall
# Farben unter durchsichtigen Stellen mit der naechsten deckenden Farbe fuellen (keine schwarzen Saeume beim Filtern)
from scipy import ndimage as ndi
holes = a0 < 0.5
if holes.any():
    _, (iy, ix) = ndi.distance_transform_edt(holes, return_indices=True)
    col = col[iy, ix]
img = np.dstack([np.clip(col, 0, 255), np.clip(a * 255, 0, 255)]).astype(np.uint8)
Image.fromarray(img, "RGBA").save(os.path.join(OUT, "texpages", PAGE))

# ---------------------------------------------------------------- Kraterfleck (flacher Trichter)
HALF = 68.0          # halbe Breite (Welt-Einheiten); Kachel = 128 - (22.11.) doppelt so gross wie vorher (34)
DEPTH = 26.0         # Engine: CRATER_DEPTH (wird mit der Resttiefe skaliert)
SEG = 16
RINGS = [0.0, 12.0, 24.0, 36.0, 48.0, 58.0, 68.0]
pts, uvs, pol = [], [], []


def rim_dist(th):
    # Abstand Kachelmitte -> Kachelrand in Richtung th (Trichterflaechen laufen von der Mitte zu den Kachelkanten)
    return 64.0 / max(abs(math.cos(th)), abs(math.sin(th)))


def add(x, z):
    th = math.atan2(z, x)
    rr_ = math.hypot(x, z)
    y = DEPTH * min(1.0, rr_ / rim_dist(th)) if rr_ > 0 else 0.0
    pts.append((x, y, z))
    uvs.append((0.5 + x / (2 * HALF), 0.5 + z / (2 * HALF)))
    return len(pts) - 1


centre = add(0.0, 0.0)
rings = []
for rad in RINGS[1:]:
    ids = []
    for k in range(SEG):
        th = 2 * math.pi * k / SEG
        ids.append(add(rad * math.cos(th), rad * math.sin(th)))
    rings.append(ids)
for k in range(SEG):
    k2 = (k + 1) % SEG
    pol.append((centre, rings[0][k2], rings[0][k]))
for j in range(len(rings) - 1):
    a, b = rings[j], rings[j + 1]
    for k in range(SEG):
        k2 = (k + 1) % SEG
        pol.append((a[k], a[k2], b[k2]))
        pol.append((a[k], b[k2], b[k]))
out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
out += ["\t%.3f %.3f %.3f" % p for p in pts]
out.append("POLYGONS %d" % len(pol))
for (i, j, k) in pol:
    # nach oben zeigen (Windungsrichtung wie die WZ-Modelle: von oben gesehen im Uhrzeigersinn)
    out.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (i, j, k, uvs[i][0], uvs[i][1], uvs[j][0], uvs[j][1], uvs[k][0], uvs[k][1]))
out.append("")
open(os.path.join(OUT, "effects", "modcraterdecal.pie"), "w", newline="\n").write("\n".join(out))

# ---------------------------------------------------------------- Erdbrocken
ER = TX.EARTH_AT
SZ = float(TX.SZ)
cp, cu = [], []
cr = np.random.default_rng(77)
LAT, LON = 4, 6
for i in range(LAT + 1):
    ph = math.pi * i / LAT
    for j in range(LON):
        th = 2 * math.pi * j / LON
        rad = 3.6 * (0.75 + 0.5 * cr.random()) if 0 < i < LAT else 3.0
        cp.append((rad * math.sin(ph) * math.cos(th), 3.0 * math.cos(ph) * 0.8, rad * math.sin(ph) * math.sin(th)))
        cu.append(((ER[0] + 20 + 30 * j / LON) / SZ, (ER[1] + 20 + 30 * i / LAT) / SZ))
cpol = []
for i in range(LAT):
    for j in range(LON):
        a = i * LON + j; b = i * LON + (j + 1) % LON; c = (i + 1) * LON + (j + 1) % LON; d = (i + 1) * LON + j
        cpol.append((a, c, b)); cpol.append((a, d, c))
out = ["PIE 3", "TYPE 200", "TEXTURE 0 page-431-trench.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(cp)]
out += ["\t%.3f %.3f %.3f" % p for p in cp]
out.append("POLYGONS %d" % len(cpol))
for (i, j, k) in cpol:
    out.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (i, j, k, cu[i][0], cu[i][1], cu[j][0], cu[j][1], cu[k][0], cu[k][1]))
out.append("")
open(os.path.join(OUT, "effects", "moddirtclod.pie"), "w", newline="\n").write("\n".join(out))
print("Kraterfleck: %s (weicher Rand), modcraterdecal.pie %d Punkte/%d Flaechen, Erdbrocken moddirtclod.pie" % (PAGE, len(pts), len(pol)))
