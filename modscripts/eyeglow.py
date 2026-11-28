"""eyeglow.py OUT - Wunsch 16.11. 21:41: Das lila Auge des Neuropa-Combots ("Hedoth") leuchtet - weicher lila Lichthof und sehr kurze
Lichtstrahlen (God-Rays), nicht zu hell (wie auf den MF-Bildern). Die Engine (modcombot) zeichnet effects/mfeyeglow.pie additiv
und zur Kamera gedreht am Augenpunkt aus mfmodular/parts.json ("eye"), leicht flackernd.  eyeglow.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
PAGE = "page-448-eyeglow.png"


def texture():
    W, H = 128, 64
    img = np.zeros((H, W, 3), float)
    purple = np.array((170, 70, 255), float); core = np.array((245, 220, 255), float)
    # links: runder Lichthof
    yy, xx = np.mgrid[0:64, 0:64]
    r = np.hypot(xx - 31.5, yy - 31.5) / 31.5
    halo = np.clip(1 - r, 0, 1) ** 2.2
    hot = np.clip(1 - r / 0.28, 0, 1) ** 2
    img[:, :64] = purple[None, None, :] * halo[..., None] + (core - purple)[None, None, :] * hot[..., None] * 0.8
    # rechts: Strahl (hell am linken Ende, nach rechts auslaufend, quer weich)
    yy, xx = np.mgrid[0:64, 0:64]
    along = np.clip(1 - xx / 63.0, 0, 1) ** 1.6
    across = np.exp(-((yy - 31.5) / 9.0) ** 2)
    img[:, 64:] = purple[None, None, :] * (along * across)[..., None]
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))


def model():
    pts = []; pol = []
    def quad(p0, p1, p2, p3, uv):
        b = len(pts); pts.extend([p0, p1, p2, p3])
        (u0, v0), (u1, v1), (u2, v2), (u3, v3) = uv
        for (a, c, d, ua, uc, ud) in ((b, b + 1, b + 2, (u0, v0), (u1, v1), (u2, v2)), (b, b + 2, b + 3, (u0, v0), (u2, v2), (u3, v3))):
            pol.append((a, c, d, ua, uc, ud)); pol.append((a, d, c, ua, ud, uc))   # beidseitig
    R = 7.0
    quad((-R, -R, 0), (R, -R, 0), (R, R, 0), (-R, R, 0), ((0.0, 1.0), (0.5, 1.0), (0.5, 0.0), (0.0, 0.0)))
    # sehr kurze Strahlen, ungleich lang
    for i, L in enumerate((15.0, 10.0, 13.0, 9.0, 14.0, 11.0, 12.5, 9.5)):
        a = math.radians(i * 45.0 + 12.0)
        dx, dy = math.cos(a), math.sin(a); nx, ny = -dy, dx
        w = 0.9; r0 = 1.5
        p0 = (dx * r0 + nx * w, dy * r0 + ny * w, 0.0); p1 = (dx * L + nx * w * 0.4, dy * L + ny * w * 0.4, 0.0)
        p2 = (dx * L - nx * w * 0.4, dy * L - ny * w * 0.4, 0.0); p3 = (dx * r0 - nx * w, dy * r0 - ny * w, 0.0)
        quad(p0, p1, p2, p3, ((0.5, 0.0), (1.0, 0.0), (1.0, 1.0), (0.5, 1.0)))
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    o += ["\t%.3f %.3f %.3f" % p for p in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c, ua, ub, uc in pol:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    o.append("")
    return "\n".join(o)


SPAGE = "page-449-eshield.png"


def shield_texture():
    """lila Energieschild wie auf dem Rimtech-Konzeptbild: durchscheinend, Sechseck-Raster, heller Rand, Kreise in der Mitte"""
    S = 128
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    u = (xx + 0.5) / S * 2 - 1; v = (yy + 0.5) / S * 2 - 1
    r = np.sqrt((u / 1.0) ** 2 + (v / 1.0) ** 2)
    edge = np.clip(1 - np.abs(r - 0.9) / 0.06, 0, 1)                 # ovaler, heller Rand (auf der langen Flaeche ein Langoval)
    inside = np.clip((0.97 - r) / 0.03, 0, 1)
    # Sechseck-Raster (Abstand zu den Kanten einer Wabe)
    q = xx / 10.0; rr = yy / 10.0 * 1.1547
    hexv = np.abs(((q + (np.floor(rr) % 2) * 0.5) % 1.0) - 0.5) + np.abs((rr % 1.0) - 0.5)
    grid = np.clip(1 - np.abs(hexv - 0.48) / 0.06, 0, 1) * 0.45
    rings = (np.clip(1 - np.abs(r - 0.35) / 0.03, 0, 1) + np.clip(1 - np.abs(r - 0.6) / 0.025, 0, 1)) * 0.6
    core = np.clip(1 - r / 0.25, 0, 1) ** 2
    base = 0.22 + 0.25 * (1 - np.clip(r, 0, 1))
    a = np.clip(base + grid + rings + edge * 0.9 + core * 0.8, 0, 1) * np.maximum(inside, edge)
    col = np.array((150, 70, 255), float)[None, None, :] * a[..., None] + np.array((90, 120, 0), float)[None, None, :] * (core + edge * 0.5)[..., None]
    Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", SPAGE))


def shield_model():
    """Flaeche in der y-z-Ebene (laengs zum Unterarm), Mitte im Ursprung, beidseitig; Groesse wird in der Engine nicht veraendert"""
    Hh, Ww = 24.0, 11.0
    pts = [(0.0, -Hh, -Ww), (0.0, -Hh, Ww), (0.0, Hh, Ww), (0.0, Hh, -Ww)]
    uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    pol = [(0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % SPAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    o += ["\t%.3f %.3f %.3f" % p for p in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c in pol:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    o.append("")
    return "\n".join(o)


RPAGE = "page-471-rallybeacon.png"


def rally_texture():
    """(16.11. 23:30) Reparatur-Sammelpunkt: stark leuchtender, leicht hellgruener Punkt - heller Kern, gruener Lichthof, vier kurze
    Lichtkreuz-Strahlen wie ein Landezonen-Licht"""
    S = 128
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    dx = (xx + 0.5 - S / 2) / (S / 2); dy = (yy + 0.5 - S / 2) / (S / 2)
    r = np.hypot(dx, dy)
    halo = np.clip(1 - r, 0, 1) ** 2.0
    core = np.clip(1 - r / 0.22, 0, 1) ** 1.5
    cross = (np.exp(-(dy / 0.045) ** 2) * np.clip(1 - np.abs(dx), 0, 1) ** 2 + np.exp(-(dx / 0.045) ** 2) * np.clip(1 - np.abs(dy), 0, 1) ** 2) * 0.55
    green = np.array((120, 255, 110), float); white = np.array((235, 255, 230), float)
    img = green[None, None, :] * np.clip(halo + cross, 0, 1)[..., None] + (white - green * 0.6)[None, None, :] * core[..., None]
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", RPAGE))


def rally_model():
    R = 10.0
    pts = [(-R, -R, 0.0), (R, -R, 0.0), (R, R, 0.0), (-R, R, 0.0)]
    uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    pol = [(0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % RPAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    o += ["\t%.3f %.3f %.3f" % p for p in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c in pol:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    o.append("")
    return "\n".join(o)


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    texture()
    open(os.path.join(OUT, "effects", "mfeyeglow.pie"), "w", encoding="latin-1", newline="").write(model())
    shield_texture()
    open(os.path.join(OUT, "effects", "mfenergyshield.pie"), "w", encoding="latin-1", newline="").write(shield_model())
    rally_texture()
    open(os.path.join(OUT, "effects", "modrallybeacon.pie"), "w", encoding="latin-1", newline="").write(rally_model())
    print("Reparatur-Sammelpunkt: effects/modrallybeacon.pie (hellgruenes Leuchtfeuer)")
    print("Neuropa-Auge: effects/mfeyeglow.pie (Lichthof + 8 kurze Strahlen, additiv); Energieschild: effects/mfenergyshield.pie")
