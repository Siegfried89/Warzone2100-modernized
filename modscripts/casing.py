"""Messing-Huelsen fuer Artillerie (Wunsch 16.11. 20:50: beim Feuern springen goldene Huelsen heraus, wie auf dem Ladebild).
  effects/brasscasing.pie (grosse Granathuelse) + texpages/page-446-casing.png. Die Engine (Effekt GRAVITON_TYPE_CASING) wirft
  sie beim Schuss indirekter Waffen seitlich aus; sie springen ein paar Mal auf und bleiben eine Weile liegen.  casing.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
PAGE = "page-446-casing.png"
SEG = 10
# (Wunsch 22.11. 16:15 "zu gross im Verhaeltnis zur Kanone - in etwa die Groesse der Kanonenrohrmuendung"): Muendung der Kanonen ~3-4
# Einheiten (halber Massstab) - vorher 8,6 breit und 17 lang
R = 1.55         # Halbmesser der Huelse
L = 7.6          # Laenge
RIM = 1.85       # Bodenrand


def texture():
    rng = np.random.RandomState(439)
    w = h = 64
    img = np.zeros((h, w, 3), float)
    # Mantel: Messing mit Laengsglanz (oben hell, Seiten dunkler) und leichtem Anlaufen
    u = (np.arange(w) + 0.5) / w
    shade = 0.55 + 0.45 * np.cos((u - 0.3) * 2 * np.pi) ** 2
    brass = np.array((214, 170, 74), float)
    n = np.array(Image.fromarray((rng.rand(8, 16) * 255).astype(np.uint8)).resize((w, 48), Image.BICUBIC)).astype(float) / 255.0
    body = brass[None, None, :] * shade[None, :, None] * (0.86 + 0.22 * n[..., None])
    tarn = np.clip((n - 0.62) * 3.0, 0, 1)[..., None]                     # braun angelaufene Stellen
    body = body * (1 - 0.45 * tarn) + np.array((120, 82, 40), float) * 0.45 * tarn
    img[0:48] = body
    # Boden (Zuender in der Mitte)
    yy, xx = np.mgrid[48:64, 0:64]
    d = np.hypot((xx % 32) - 16, yy - 56)
    base = np.array((176, 134, 58), float)[None, None, :] * (0.8 + 0.2 * (d < 7)[..., None])
    base = np.where((d < 3.2)[..., None], np.array((150, 150, 146), float)[None, None, :], base)
    img[48:64] = base
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))
    # (Wunsch 22.11. 16:15 "soll mehr glaenzen (specular maps)"): Glanzkarte - blankes Messing glaenzt stark, angelaufene Stellen
    # matter, der Zuender (Stahl) mittel
    spec = np.zeros((h, w, 3), float)
    spec[0:48] = (235.0 * (1 - 0.55 * tarn) * (0.9 + 0.1 * shade[None, :, None]))
    spec[48:64] = np.where((d < 3.2)[..., None], 150.0, 205.0)
    Image.fromarray(np.clip(spec, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE[:-4] + "_sm.png"))
    nm = np.zeros((h, w, 3), np.uint8); nm[...] = (128, 128, 255)   # glatte Oberflaeche (Normalenkarte gehoert vor die Glanzkarte)
    Image.fromarray(nm, "RGB").save(os.path.join(OUT, "texpages", PAGE[:-4] + "_nm.png"))


def model():
    pts = []; pol = []
    def p(x, y, z): pts.append((x, y, z)); return len(pts) - 1
    # Huelse liegt entlang y (Boden unten bei y=0, Muendung oben) - der Effekt dreht sie beim Fliegen und legt sie hin
    rings = [(0.0, RIM), (1.4, RIM), (1.4, R), (L * 0.78, R), (L, R * 0.92)]
    idx = []
    for (y, r) in rings:
        row = []
        for k in range(SEG):
            a = 2 * math.pi * k / SEG
            row.append(p(r * math.cos(a), y, r * math.sin(a)))
        idx.append(row)
    for j in range(len(rings) - 1):
        v0 = rings[j][0] / L * 0.75; v1 = rings[j + 1][0] / L * 0.75
        for k in range(SEG):
            k2 = (k + 1) % SEG
            u0 = k / SEG; u1 = (k + 1) / SEG
            a, b, c, d = idx[j][k], idx[j][k2], idx[j + 1][k2], idx[j + 1][k]
            pol.append((a, c, b, (u0, v0), (u1, v1), (u1, v0)))
            pol.append((a, d, c, (u0, v0), (u0, v1), (u1, v1)))
    # Boden (Zuender) und Muendung (dunkel innen = Bodenfarbe)
    cb = p(0.0, 0.0, 0.0); ct = p(0.0, L - 0.6, 0.0)
    for k in range(SEG):
        k2 = (k + 1) % SEG
        a1 = 2 * math.pi * k / SEG; a2 = 2 * math.pi * k2 / SEG
        uv = lambda a: (0.25 + 0.2 * math.cos(a), 0.875 + 0.1 * math.sin(a))
        pol.append((cb, idx[0][k], idx[0][k2], (0.25, 0.875), uv(a1), uv(a2)))
        pol.append((ct, idx[-1][k2], idx[-1][k], (0.75, 0.875), (0.75 + 0.2 * math.cos(a2), 0.875 + 0.1 * math.sin(a2)), (0.75 + 0.2 * math.cos(a1), 0.875 + 0.1 * math.sin(a1))))
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "NORMALMAP 0 %s" % (PAGE[:-4] + "_nm.png"), "SPECULARMAP 0 %s" % (PAGE[:-4] + "_sm.png"), "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    o += ["\t%.3f %.3f %.3f" % q for q in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c, ua, ub, uc in pol:
        o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    o.append("")
    return "\n".join(o)


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    texture()
    open(os.path.join(OUT, "effects", "brasscasing.pie"), "w", encoding="latin-1", newline="").write(model())
    print("Messinghuelse: effects/brasscasing.pie")
