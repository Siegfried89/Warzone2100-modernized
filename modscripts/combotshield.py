"""combotshield.py OUT - (Wunsch 19.11. 23:00) "Auch Energieschilde sehe ich nicht (hier wuerde sich der Supreme-Commander-Schildeffekt
anbieten, nur viel sichtbarer, deutlich blauer, und die Form ..." + Konzept-Skizze: ovaler Energieschild vor dem Unterarm).
Ersetzt die beiden Leucht-Anbauten der Combot-Schildarme:
 - effects/mfenergyshield.pie (Energy Shield Arm, alle Konzerne): hohes Oval
 - effects/mfroundshield.pie (Round Energy Shield Arm): runderes Oval
beide in der Ebene laengs zum Unterarm (y-z, wie bisher), beidseitig, mit neuer Textur page-480-combotshield.png:
kraeftiges Blau, zum Rand heller (wie das Leuchten am Rand einer Supreme-Commander-Kuppel), feines Wabenmuster, Energie-Schlieren,
hell leuchtender Rand. Ausserhalb des Ovals Alpha 0 (die Engine verwirft diese Pixel) -> saubere Ovalform auf einem Viereck.
Die Engine (modcombot::drawEffectPiece) zeichnet das Teil zweimal: durchscheinend (blaue Flaeche, deckt auch auf hellem Boden) und
additiv (Leuchten), beides pulsierend. Laeuft NACH eyeglow.py und conceptarms.py."""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); EF = os.path.join(OUT, "effects")
PAGE = "page-480-combotshield.png"
S = 256

yy, xx = np.mgrid[0:S, 0:S].astype(float)
u = (xx + 0.5) / S * 2 - 1          # quer (z)
v = (yy + 0.5) / S * 2 - 1          # laengs (y)
r = np.hypot(u, v)
inside = r < 1.0
# Grundflaeche: kraeftiges Blau, zum Rand hin heller (Fresnel-artig wie die SupCom-Kuppel)
fill = 0.42 + 0.38 * r ** 2.2
# Waben (Sechseck-Raster), fein
hx = u * 9.0; hy = v * 9.0 / math.sqrt(3) * 2
cell = np.abs(np.sin(hx * math.pi) * np.sin((hy + (np.floor(hx) % 2) * 0.5) * math.pi))
honey = (1 - np.clip(cell * 3.0, 0, 1)) * 0.30
# Energie-Schlieren (Interferenz zweier Wellen)
waves = 0.07 * np.sin(u * 7.3 + v * 3.1) * np.sin(v * 9.7 - u * 2.3)
# Rand: heller Saum mit fast weissem Kern
rim = np.exp(-((r - 0.95) / 0.035) ** 2) * 1.15 + np.exp(-((r - 0.86) / 0.02) ** 2) * 0.35
inten = np.clip(fill + honey + waves, 0, 1.3)
blue = np.array((34, 104, 255), float); light = np.array((150, 210, 255), float); white = np.array((225, 245, 255), float)
col = blue[None, None, :] * inten[..., None] + (light - blue * 0.5)[None, None, :] * (honey * 1.6)[..., None]
col = col + white[None, None, :] * np.clip(rim, 0, 1.2)[..., None]
img = np.zeros((S, S, 4), np.uint8)
img[..., :3] = np.clip(col, 0, 255).astype(np.uint8)
img[..., 3] = np.where(inside, 255, 0).astype(np.uint8)
os.makedirs(TP, exist_ok=True)
Image.fromarray(img, "RGBA").save(os.path.join(TP, PAGE))


def oval(H, W, name):
    """Viereck in der y-z-Ebene (laengs zum Unterarm), Mitte im Ursprung, beidseitig; die Textur schneidet das Oval aus"""
    pts = [(0.0, -H, -W), (0.0, -H, W), (0.0, H, W), (0.0, H, -W)]
    uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    pol = [(0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    o += ["\t%.3f %.3f %.3f" % p for p in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c in pol:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    os.makedirs(EF, exist_ok=True)
    open(os.path.join(EF, name), "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")


oval(27.0, 14.5, "mfenergyshield.pie")   # hohes Oval vor dem Unterarm (wie auf der Skizze)
oval(21.0, 17.5, "mfroundshield.pie")    # runderes Oval
print("Combot-Energieschilde: blaue Ovale (SupCom-Stil), Textur %s" % PAGE)
