"""mfblade.py OUT - (19.11. "Bewaffnung aus dem ersten Bild": der blaue Rimtech-Combot schwingt ein langes, blau leuchtendes
Energieschwert) Die MF-Laserschwert-Arme haben im Original nur Hand und Griff; die Klinge war ein Leuchteffekt. Hier: leuchtende
Klinge effects/mflaserblade.pie (additiv, cyan/weiss, zwei gekreuzte Flaechen) als Anbau ("fx") an der Hand jedes Laserschwert-Arms
(alle drei Konzerne). Lage wie die Klinge des Katana-Arms: Griff an der Hand, Klinge laeuft in +z (Bein-/Armmodell-Koordinaten).
Laeuft NACH mfparts.py (liest/schreibt mfmodular/parts.json und die Hand-Modelle)."""
import sys, os, json, re
import numpy as np
from PIL import Image

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies")
TPG = "page-1399-mflaserblade.png"
L0, L1 = 2.0, 64.0          # Klinge von / bis (z, Hand-Koordinaten)
HW = 2.9                    # halbe Breite (y)
HT = 0.9                    # halbe Dicke (x)


def texture():
    """laengliches Leuchten: weisser Kern, cyanblauer Rand, weich auslaufend; Spitze und Griff-Ende weich"""
    W, H = 64, 256
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    u = (xx + 0.5) / W * 2 - 1           # quer
    v = (yy + 0.5) / H                   # laengs (0 = Spitze, 1 = Griff)
    core = np.exp(-(u / 0.22) ** 2)
    glow = np.exp(-(u / 0.62) ** 2)
    ends = np.clip(v / 0.10, 0, 1) ** 1.2 * np.clip((1 - v) / 0.04, 0, 1)
    c1 = np.array((40, 150, 255), float); c2 = np.array((230, 250, 255), float)
    img = (c1[None, None] * glow[..., None] * 0.9 + c2[None, None] * core[..., None]) * ends[..., None]
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", TPG))


def model():
    P = []; F = []
    def quad(a, b, c, d):
        k = len(P); P.extend([a, b, c, d])
        uv = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
        for tri in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):   # beidseitig
            F.append([(k + i, uv[i]) for i in tri])
    # breite Flaeche (y-z) und schmale Flaeche (x-z): Spitze bei z = L1, Griff bei z = L0
    quad((0, -HW, L1), (0, HW, L1), (0, HW, L0), (0, -HW, L0))
    quad((-HT * 1.6, 0, L1), (HT * 1.6, 0, L1), (HT * 1.6, 0, L0), (-HT * 1.6, 0, L0))
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % TPG, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    o += ["\t%.3f %.3f %.3f" % p for p in P]
    o.append("POLYGONS %d" % len(F))
    for f in F:
        o.append("\t200 3 %d %d %d %s" % (f[0][0], f[1][0], f[2][0], " ".join("%.4f %.4f" % uv for _, uv in f)))
    return "\n".join(o) + "\n"


def points(pie):
    t = open(pie, encoding="latin-1").read().replace("\r", "")
    m = re.search(r"POINTS (\d+)\n", t)
    n = int(m.group(1))
    return np.array([[float(x) for x in l.split()[:3]] for l in t[m.end():].split("\n")[:n]])


def main():
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
    texture()
    open(os.path.join(OUT, "effects", "mflaserblade.pie"), "w", encoding="latin-1", newline="\n").write(model())
    pj = os.path.join(OUT, "mfmodular", "parts.json")
    P = json.load(open(pj))
    n = 0
    for d in P["parts"]:
        if d.get("file") != "LaserSword" or d.get("kind") != "arm" or len(d.get("pies", [])) < 3:
            continue
        pts = points(os.path.join(BD, d["pies"][2]))
        hilt = pts[(pts[:, 2] > 3.0) & (pts[:, 2] < 12.0)]
        if len(hilt) < 3:
            hilt = pts
        x = float((hilt[:, 0].min() + hilt[:, 0].max()) / 2 + 0.5 * np.sign((hilt[:, 0].min() + hilt[:, 0].max()) / 2 or 1))
        z = float(hilt[:, 2].max()) - 1.0
        d["fx"] = dict(piece=2, pos=[round(x, 3), -3.0, round(z, 3)], model="mflaserblade.pie")
        n += 1
    json.dump(P, open(pj, "w"))
    print("Laserschwert: leuchtende Klinge effects/mflaserblade.pie an %d Armen" % n)


if __name__ == "__main__":
    main()
