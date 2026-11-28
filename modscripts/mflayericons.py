"""mflayericons.py OUT - (Wunsch 21.11. 17:59/18:04 "Die Surface-Orbit-Underground-Knoepfe zusaetzlich wieder oben rechts darstellen, mit dem
coolen Icon von MF, das die Ebenen mit dem Gitternetz darstellt" - bestaetigt mit Bild aus MF: Orbit / Oberflaeche (Gitter) / Untergrund).
Die drei MF-Ebenen-Symbole (menumulti.tbd 28 Orbit, 30 Oberflaeche, 32 Untergrund; 29x29, 565) werden doppelt so gross (weich) an
images/mfui.img angehaengt, je normal und aktiv (aktiv = bernsteinfarben wie die gewaehlte Ebene in MF).
Reihenfolge = modui.h L_ORBIT .. L_UNDER_ON (nach B_STOP_ON). Laeuft NACH mfwzbtn.py.   mflayericons.py OUT"""
import sys, os
sys.path.insert(0, "/home/claude/w")
import numpy as np
from PIL import Image
from tb import load
from tb2 import render_obj

OUT = sys.argv[1]
D = os.path.join(OUT, "images", "mfui")
os.makedirs(D, exist_ok=True)
M, TM = load("/home/claude/w/mf_ui/menumulti.tbd")


def amber(im):
    a = np.array(im.convert("RGBA")).astype(np.float32)
    lum = (0.30 * a[..., 0] + 0.59 * a[..., 1] + 0.11 * a[..., 2]) / 255.0
    lo, mid, hi = np.array([60, 30, 8]), np.array([235, 140, 40]), np.array([255, 235, 170])
    t = np.clip(lum * 1.15, 0, 1)[..., None]
    col = np.where(t < 0.55, lo + (mid - lo) * (t / 0.55), mid + (hi - mid) * ((t - 0.55) / 0.45))
    a[..., :3] = col
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


names = []
for key, idx in (("orbit", 28), ("surface", 30), ("under", 32)):
    im = render_obj(M, TM, idx, "565").convert("RGBA")
    im = im.resize((im.width * 2, im.height * 2), Image.LANCZOS)
    im.save(os.path.join(D, "layer_%s.png" % key)); names.append("layer_%s.png" % key)
    amber(im).save(os.path.join(D, "layer_%s_on.png" % key)); names.append("layer_%s_on.png" % key)
img = os.path.join(OUT, "images", "mfui.img")
lines = [l for l in open(img).read().split("\n") if l.strip() and "layer_" not in l]
lines += ["0,0,%s" % n for n in names]
open(img, "w", newline="\n").write("\n".join(lines) + "\n")
print("MF-Ebenen-Symbole: %d Bilder (Orbit, Oberflaeche, Untergrund je normal/aktiv)" % len(names))
