"""recolor_case.py PAGE.png [VORSCHAU.png] - Wunsch 16.11. 19:10: Bagger in sauberem Baumaschinen-Gelb (wie CASE-Bagger auf dem Referenzbild)
statt rostig-fleckig. Gelbe Flaechen inkl. Schmutzflecken darin -> einheitliches Gelb mit leichter Schattierung; dunkle Rillen bleiben als
feine Linien; Fenster (blau), Schriftzug (rot), Grau-/Schwarzteile (Ketten, Gitter, Schaufel) bleiben."""
import sys
import numpy as np
from PIL import Image, ImageFilter

src = sys.argv[1]; prev = sys.argv[2] if len(sys.argv) > 2 else None
im = Image.open(src).convert("RGBA"); a = np.asarray(im).astype(np.float32) / 255
rgb = a[..., :3]; L = rgb @ np.array([0.299, 0.587, 0.114])
mx = rgb.max(-1); mn = rgb.min(-1); sat = (mx - mn) / (mx + 1e-6); d = mx - mn + 1e-6
r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60
yellow = (h > 18) & (h < 62) & (sat > 0.35) & (mx > 0.12)
blur = lambda x, s: np.asarray(Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(s))).astype(np.float32) / 255
H, W = L.shape
white = (mn > 0.92) | (a[..., 3] < 0.05)
keep = np.zeros_like(yellow)
for x0, y0, x1, y1 in ((0, 0, 96, 70), (0, 68, 40, 116), (205, 74, 252, 127)):   # Gitter/Ketten oben links, Fenster, graues Gelenk (Seite 256 px)
    keep[int(y0 * H / 256):int(y1 * H / 256), int(x0 * W / 256):int(x1 * W / 256)] = True
region = ~white & ~keep & (((h >= 0) & (h < 70)) | (L < 0.22))
blue = (h > 170) & (h < 270) & (sat > 0.25)
red = ((h < 12) | (h > 340)) & (sat > 0.55) & (mx > 0.45)
grey = (sat < 0.18) & (mx > 0.25)
target = region & ~blue & ~red & ~grey
# Schattierung: nur grobe Helligkeit der gelben Pixel (Flecken herausgemittelt)
Ly = np.where(yellow, L, 0); wy = blur(yellow.astype(np.float32), 6) + 1e-3
Ls = blur(Ly, 6) / wy
ref = np.median(Ls[target]) if target.any() else 0.5
shade = np.clip(0.86 + 0.40 * (Ls - ref), 0.70, 1.06)[..., None]
CASE = np.array([0.93, 0.70, 0.22])   # (19:56) weicheres echtes Baustellengelb, nah am New-Paradigm-Gelb (255,176,53)
new = CASE * shade
# feine dunkle Linien (Rillen, Kanten) behalten, Schmutz-Flecken nur leicht
Lsm = blur(L, 2.5)
line = np.clip((Lsm - L - 0.20) / 0.20, 0, 1) * (L < 0.25)
new = new * (1 - 0.55 * line[..., None]) + np.array([0.12, 0.09, 0.04]) * 0.55 * line[..., None]
out = rgb.copy(); out[target] = new[target]
o = (np.clip(np.dstack([out, a[..., 3:4]]), 0, 1) * 255).astype(np.uint8)
Image.fromarray(o, "RGBA").save(src)
if prev: Image.fromarray(o, "RGBA").resize((512, 512)).save(prev)
print("Bagger-Gelb: %.0f %% der Seite umgefaerbt" % (100 * target.mean()))
