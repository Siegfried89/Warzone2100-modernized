"""rocketpit.py OUT - Wunsch 17.11. 14:45: "die Raketenstellung von der doch sehr dunklen Sandsacktextur heller machen".
Die Scav-Raketenstellung (exrocket.pie, auch die gedrehten exrocket_r*.pie und alle sc_exrocket_*.pie, auf denen Verteidigungen der
anderen Fraktionen im Scav-Look stehen) nimmt ihre Sandsaecke aus einem Band der Waffen-Texturseite page-17 (y 192..320).
Das Band wird als eigene Seite page-473-rocketpit.png (1024 x 128) kopiert und aufgehellt; die Modelle zeigen auf die neue Seite
(v umgerechnet). page-17 selbst bleibt unveraendert (andere Waffen nutzen sie).   Laeuft NACH sc_post.py und pits.py."""
import sys, os, glob, re
import numpy as np
from PIL import Image

OUT = sys.argv[1]
SRC = "/tmp/claude-0/cmp/base/texpages/page-17-droid-weapons.png"
BASE = "/tmp/claude-0/cmp/base/structs/exrocket.pie"
PAGE = "page-473-rocketpit.png"
Y0, YH = 192, 128

src = np.asarray(Image.open(SRC).convert("RGBA")).astype(np.float64)
band = src[Y0:Y0 + YH].copy()
rgb = band[..., :3]
lum = rgb.mean(2, keepdims=True)
rgb = lum + (rgb - lum) * 0.95
rgb = 255.0 * np.power(np.clip(rgb / 255.0, 0, 1), 0.72) * 1.22      # deutlich heller, Kontrast bleibt
band[..., :3] = np.clip(rgb, 0, 255)
Image.fromarray(band.astype(np.uint8), "RGBA").save(os.path.join(OUT, "texpages", PAGE), optimize=True)


def remap(text):
    out = []
    lines = text.split("\n")
    sect = None
    for ln in lines:
        t = ln.strip().split()
        if t and t[0] == "TEXTURE" and "page-17-droid-weapons" in ln:
            ln = re.sub(r"page-17-droid-weapons\.png", PAGE, ln)
            parts = ln.split()
            if len(parts) >= 5:
                ln = "TEXTURE 0 %s 0 0" % PAGE
        if t and t[0] == "POLYGONS": sect = "P"; out.append(ln); continue
        if t and t[0] in ("CONNECTORS", "LEVEL", "LEVELS", "POINTS", "NORMALS", "SHADOWPOINTS", "SHADOWPOLYGONS", "ANIMOBJECT"): sect = None
        if sect == "P" and len(t) > 2:
            flags = t[0]; n = int(t[1])
            idx = t[2:2 + n]; uv = [float(x) for x in t[2 + n:2 + 3 * n]]
            for k in range(n):
                v = uv[2 * k + 1]
                uv[2 * k + 1] = min(1.0, max(0.0, (v * 1024.0 - Y0) / YH))
            rest = t[2 + 3 * n:]
            ln = "\t" + " ".join([flags, str(n)] + idx + ["%.6f" % x for x in uv] + rest)
        out.append(ln)
    return "\n".join(out)


sd = os.path.join(OUT, "structs")
done = 0
targets = set(glob.glob(os.path.join(sd, "exrocket*.pie")) + glob.glob(os.path.join(sd, "sc_exrocket_*.pie")))
# die Grundform (A0BaBaRocketPit nutzt EXROCKET.PIE aus den Spieldaten) als Mod-Kopie mitliefern
if not any(os.path.basename(p).lower() == "exrocket.pie" for p in targets):
    dst = os.path.join(sd, "exrocket.pie")
    open(dst, "w", newline="\n").write(open(BASE, encoding="latin-1").read())
    targets.add(dst)
def in_band(text):
    """nur Modelle, deren Texturkoordinaten ganz im Band liegen (die _col/_nex-Zwillinge sind andere Modelle)"""
    sect = None
    for ln in text.split("\n"):
        t = ln.strip().split()
        if t and t[0] == "POLYGONS": sect = "P"; continue
        if t and t[0] in ("CONNECTORS", "LEVEL", "LEVELS", "POINTS"): sect = None
        if sect == "P" and len(t) > 2:
            n = int(t[1]); uv = [float(x) for x in t[2 + n:2 + 3 * n]]
            if any(not (Y0 / 1024.0 - 1e-4 <= v <= (Y0 + YH) / 1024.0 + 1e-4) for v in uv[1::2]): return False
    return True


for p in sorted(targets):
    s = open(p, encoding="latin-1").read()
    if "page-17-droid-weapons" not in s or not in_band(s): continue
    open(p, "w", encoding="latin-1", newline="\n").write(remap(s))
    done += 1
print("Raketenstellung heller: %d Modelle auf %s" % (done, PAGE))
