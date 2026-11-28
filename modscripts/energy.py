"""energy.py OUT -> Energiewirtschaft nach MF (Plan L): Lavafeld (Feature A0LavaField, 2x2, gluehender Tuempel mit Felsrand; 4000 MJ Vorrat in der Engine,
Hover-Trucks schuerfen 3 MJ/s), Solarpaneel A0SolarPanel (+1 MJ/s) und Energiebank A0EnergyBank (+1000 MJ Obergrenze), beide mit dem Spaten baubar.
Die Zahlen stehen in MF-Werte.csv; die Engine (modlava.cpp) rechnet sie.     energy.py OUT"""
import sys, os, json, copy, math
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

OUT = sys.argv[1]
PAGE = "page-445-lava.png"
SIZE = 512.0
rng = np.random.RandomState(445)

# ---------------------------------------------------------------- Textur
def lava_tex(n=256):
    base = np.zeros((n, n))
    for sigma, w in ((24, 1.0), (10, 0.6), (4, 0.3)):
        base += gaussian_filter(rng.rand(n, n), sigma, mode="wrap") * w
    base = (base - base.min()) / (base.max() - base.min())
    cracks = np.abs(gaussian_filter(rng.rand(n, n), 6, mode="wrap") - gaussian_filter(rng.rand(n, n), 9, mode="wrap"))
    cracks = (cracks - cracks.min()) / (cracks.max() - cracks.min())
    heat = np.clip(0.55 * base + 0.9 * (1.0 - np.clip(cracks * 6.0, 0, 1)) * 0.5 + 0.1, 0, 1)
    r = np.clip(120 + 255 * heat, 0, 255); g = np.clip(20 + 210 * heat ** 1.7, 0, 255); b = np.clip(0 + 70 * heat ** 4, 0, 255)
    img = np.stack([r, g, b], axis=-1).astype(np.uint8)
    # dunkle Krustenflecken
    crust = gaussian_filter(rng.rand(n, n), 7, mode="wrap") > 0.585
    img[crust] = (img[crust] * 0.28).astype(np.uint8)
    return img

SW = [(46, 40, 38), (78, 70, 64), (120, 124, 130), (58, 62, 70), (30, 70, 140), (80, 140, 210), (230, 190, 40), (60, 170, 80), (230, 120, 30), (170, 100, 60)]
def build_page():
    a = np.zeros((512, 512, 4), np.uint8); a[..., 3] = 255
    a[0:256, 0:256, :3] = lava_tex()
    for i, c in enumerate(SW):
        a[256:264, 8 * i:8 * i + 8, :3] = c
    # Felsstruktur (grau-braun, gemasert) rechts oben
    n = 256
    rock = gaussian_filter(rng.rand(n, n), 3, mode="wrap")
    rock = (rock - rock.min()) / (rock.max() - rock.min())
    a[0:256, 256:512, 0] = (50 + 60 * rock).astype(np.uint8)
    a[0:256, 256:512, 1] = (44 + 52 * rock).astype(np.uint8)
    a[0:256, 256:512, 2] = (40 + 44 * rock).astype(np.uint8)
    return Image.fromarray(a, "RGBA")

def sw(i):
    return ((8 * i + 4) / SIZE, 260.0 / SIZE)

# ---------------------------------------------------------------- Modell
class Model:
    def __init__(self):
        self.pts = []; self.pol = []
    def p(self, v):
        self.pts.append(tuple(float(c) for c in v)); return len(self.pts) - 1
    def tri(self, a, b, c, uvs, up=None):
        if up is not None:
            A, B, C = (np.array(self.pts[i]) for i in (a, b, c))
            n = np.cross(B - A, C - A)
            if n @ up < 0: b, c = c, b; uvs = (uvs[0], uvs[2], uvs[1])
        self.pol.append((a, b, c, uvs))
    def box(self, x0, x1, y0, y1, z0, z1, swatch):
        c = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2]); u = sw(swatch)
        for q in (((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)), ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)),
                  ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)), ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)),
                  ((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0))):
            ids = [self.p(x) for x in q]
            cen = np.mean([self.pts[i] for i in ids], axis=0)
            self.tri(ids[0], ids[1], ids[2], (u, u, u), cen - c); self.tri(ids[0], ids[2], ids[3], (u, u, u), cen - c)
    def text(self):
        out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.pol))
        for a, b, c, uv in self.pol:
            out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]))
        out += ["CONNECTORS 1", "\t0 0 0", ""]
        return "\n".join(out)

def lava_model():
    m = Model(); up = np.array([0, 1, 0])
    R = 104.0; N = 28
    def puv(x, z, y=0):   # planare Abbildung des Tuempels auf die Lavatextur (obere linke Haelfte der Seite)
        return (((x / 256.0) + 0.5) * 255.0 / SIZE, ((z / 256.0) + 0.5) * 255.0 / SIZE)
    cen = m.p((0, 6, 0))
    ring = []
    for i in range(N):
        a = 2 * math.pi * i / N; rr = R * (1.0 + 0.10 * math.sin(3 * a) + 0.06 * math.sin(7 * a + 1))
        ring.append(m.p((rr * math.cos(a), 3, rr * math.sin(a))))
    for i in range(N):
        a, b = ring[i], ring[(i + 1) % N]
        m.tri(cen, a, b, (puv(0, 0), puv(*[m.pts[a][0], m.pts[a][2]]), puv(*[m.pts[b][0], m.pts[b][2]])), up)
    # Blasen (kleine helle Kegel)
    for k in range(7):
        a = rng.rand() * 2 * math.pi; r = rng.rand() * R * 0.6; x, z = r * math.cos(a), r * math.sin(a); h = 9 + rng.rand() * 9; w = 7 + rng.rand() * 6
        t = m.p((x, 6 + h, z)); base = [m.p((x + w * math.cos(q), 6, z + w * math.sin(q))) for q in (0, 2.1, 4.2)]
        for i in range(3):
            m.tri(t, base[i], base[(i + 1) % 3], (puv(x, z), puv(x + 8, z), puv(x, z + 8)), np.array([x, 6, z]) * 0 + np.array([0, 1, 0]) * 0.01 + (np.array(m.pts[base[i]]) - np.array([x, 6, z])))
    # Felsrand: dunkle Brocken im Ring
    for i in range(18):
        a = 2 * math.pi * i / 18 + rng.rand() * 0.2; rr = R * 1.02 + rng.rand() * 16
        cx, cz = rr * math.cos(a), rr * math.sin(a); s = 12 + rng.rand() * 16; h = 10 + rng.rand() * 22
        sh = (0 if rng.rand() < 0.5 else 1)
        m.box(cx - s, cx + s, 0, h, cz - s * 0.8, cz + s * 0.8, sh)
    return m

def solar_model():
    m = Model()
    m.box(-18, 18, 0, 6, -18, 18, 3)              # Sockel
    m.box(-3, 3, 6, 30, -3, 3, 2)                 # Mast
    steps = 8
    for i in range(steps):                        # geneigtes Paneel: Stufen ansteigend nach hinten
        y0 = 30 + 5 * i; z0 = -48 + 12 * i
        for c in range(6):                        # sechs Zellen je Reihe, Fugen dazwischen
            x0 = -46 + 15.5 * c
            m.box(x0, x0 + 14, y0, y0 + 3, z0, z0 + 11, 4 if (i + c) % 2 == 0 else 5)
    m.box(-47, 47, 29, 31, -49, -47, 2)           # Rahmenkante unten vorn
    m.box(-47, 47, 68, 70, 46, 48, 2)             # Rahmenkante oben hinten
    m.box(-4, 4, 14, 62, 20, 26, 3)               # Stuetze unter dem Paneel
    return m

def bank_model():
    m = Model()
    m.box(-30, 30, 0, 8, -30, 30, 3)              # Wanne
    for i, x in enumerate((-20, 0, 20)):
        m.box(x - 6, x + 6, 8, 74, -13, 13, 6 if i != 1 else 7)   # Zellen (gelb / gruen / gelb)
        m.box(x - 3, x + 3, 74, 80, -4, 4, 9)                     # Pole (Kupfer)
    m.box(-26, 26, 80, 84, -3, 3, 9)              # Sammelschiene
    m.box(-27, 27, 36, 40, -14, -13, 8); m.box(-27, 27, 36, 40, 13, 14, 8)   # Warnstreifen
    return m

def main():
    os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    build_page().save(os.path.join(OUT, "texpages", PAGE))
    # (16.11. 19:28) "Lass die Lava komplett draussen. Das passt nicht zu WZ." -> (19.11.) "Als Uranquelle werden wir die MF Lavafelder im
    # Untergrund anlegen": das Lavafeld-Feature ist wieder da, die Engine (modlava) legt es nur im Untergrund an (Uran fuer die Harvester)
    for d, fn, mdl in (("structs", "mfsolar.pie", solar_model()), ("structs", "mfbank.pie", bank_model()), ("features", "mflava.pie", lava_model())):
        os.makedirs(os.path.join(OUT, d), exist_ok=True)
        open(os.path.join(OUT, d, fn), "w", encoding="latin-1", newline="").write(mdl.text())
    fp = os.path.join(OUT, "stats", "features.json"); F = json.load(open(fp, encoding="utf-8"))
    F["A0LavaField"] = {"id": "A0LavaField", "name": "Lava Field (Uranium)", "model": "mflava.pie", "type": "BOULDER", "width": 2, "breadth": 2,
                        "damageable": 0, "hitpoints": 5000, "armour": 50, "startVisible": 0, "tileDraw": 1}
    json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    sp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(sp, encoding="utf-8"))
    for sid, nm, mdl, hp, bp, cost, extra in (("A0SolarPanel", "Solar Panel", "mfsolar.pie", 120, 20, 150, {"incomeProvide": 1}),
                                              ("A0EnergyBank", "Energy Bank", "mfbank.pie", 240, 30, 200, {"storageProvide": 1000})):
        s = copy.deepcopy(S["A0PowerPole"])
        s.update({"id": sid, "name": nm, "type": "GENERIC", "structureModel": [mdl], "width": 1, "breadth": 1, "hitpoints": hp, "buildPoints": bp,
                  "buildPower": cost, "armour": 3, "thermal": 3, "height": 3})
        s.update(extra)
        s.pop("requiresPower", None)
        S[sid] = s
    # Die MF-Bauten mit Energiefunktion (aus mfstruct.py, bisher nur Kulissen vom Typ WALL) bekommen ihre MF-Wirkung -- Werte aus MF-Werte.csv:
    # Matter Converter: Obergrenze +1750; Energy Bank: Obergrenze +1000; Solar Panels: +1 MJ/s. Eigene Ids bleiben (MFS_X3 usw. = MF-Modelle).
    MFE = {"Matter Converter": dict(storageProvide=1750, hitpoints=900, buildPoints=200, buildPower=800),
           "Energy Bank": dict(storageProvide=1000, hitpoints=350, buildPoints=30, buildPower=200),
           "Solar Panels": dict(incomeProvide=1, hitpoints=200, buildPoints=20, buildPower=150)}
    nf = 0
    for k, v in S.items():
        if not (isinstance(v, dict) and k.startswith("MFS_")): continue
        fam = v.get("name", "").rsplit(" ", 1)[0]
        if fam in MFE:
            v.update(MFE[fam]); v["type"] = "GENERIC"; v.pop("requiresPower", None); nf += 1
    print("MF-Energiebauten mit Wirkung:", nf)
    # Wunsch 16.11. 18:16: "Das Solarpanel ist nicht aus MF" -> A0SolarPanel / A0EnergyBank bekommen das ORIGINAL-MF-Modell
    # (aus mfstruct.py; Variante X bevorzugt), die selbst gebauten Modelle mfsolar.pie / mfbank.pie werden nicht mehr benutzt.
    for sid, fam in (("A0SolarPanel", "Solar Panels"), ("A0EnergyBank", "Energy Bank")):
        cands = sorted(k for k, v in S.items() if isinstance(v, dict) and k.startswith("MFS_") and v.get("name", "").rsplit(" ", 1)[0] == fam)
        cands.sort(key=lambda k: (0 if k.startswith("MFS_X") else 1, k))
        if cands:
            S[sid]["structureModel"] = list(S[cands[0]]["structureModel"])
            S[sid]["height"] = S[cands[0]].get("height", 1)
            print("  %s nutzt jetzt das MF-Modell %s (%s)" % (sid, S[sid]["structureModel"][0], cands[0]))
    json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); R = json.load(open(rp, encoding="utf-8"))
    rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
    for sid in ("A0SolarPanel", "A0EnergyBank"):
        if sid not in rs: rs.append(sid)
    json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Energie: Solarpaneel, Energiebank, Lavafeld (Uran, nur Untergrund) angelegt")

main()
