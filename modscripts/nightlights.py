"""nightlights.py OUT - Wunsch 17.11. 20:44: warmweisse Nachtlichter (wie die Landezonen-Lichter, aber kleiner und ruhig).
effects/modnightlight.pie (Billboard-Quadrat, Textur page-1324-nightlight.png: warmweisser Lichthof mit hellem Kern, kaum Strahlen).
Die Engine (modnightlights) blendet sie nachts auf Masten, Kraenen, Tuermen, Bohrtuermen und Dachecken grosser Gebaeude ein."""
import sys, os
import numpy as np
from PIL import Image
OUT = sys.argv[1]
PAGE = "page-1324-nightlight.png"
S = 128
yy, xx = np.mgrid[0:S, 0:S].astype(float)
dx = (xx + 0.5 - S / 2) / (S / 2); dy = (yy + 0.5 - S / 2) / (S / 2)
r = np.hypot(dx, dy)
halo = np.clip(1 - r, 0, 1) ** 2.4
core = np.clip(1 - r / 0.16, 0, 1) ** 1.3
cross = (np.exp(-(dy / 0.03) ** 2) * np.clip(1 - np.abs(dx), 0, 1) ** 3 + np.exp(-(dx / 0.03) ** 2) * np.clip(1 - np.abs(dy), 0, 1) ** 3) * 0.22
warm = np.array([255.0, 200.0, 130.0]); hot = np.array([255.0, 246.0, 228.0])
img = warm[None, None, :] * np.clip(halo * 0.85 + cross, 0, 1)[..., None] + np.clip(hot - warm * 0.5, 0, 255)[None, None, :] * core[..., None]
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))
R = 9.0
pts = [(-R, -R, 0.0), (R, -R, 0.0), (R, R, 0.0), (-R, R, 0.0)]
uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"] + ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS 4"]
for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
    o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
open(os.path.join(OUT, "effects", "modnightlight.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")
print("Nachtlichter: effects/modnightlight.pie (warmweiss, page-1324)")
