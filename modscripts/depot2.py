"""Munitionsdepot in 3 Varianten (Wunsch 16.11.): statt der hellen eigenen Sandsaecke
  A0BaBaAmmoDepot      quadratische Sandsackstellung (pitsq.pie) + Munitionskisten
  A0BaBaAmmoDepotHex   sechseckige Sandsackstellung (pithx.pie) + Munitionskisten
  A0BaBaAmmoDepotPit   Scav-Moerserstellung ohne Moerser (BLBRMRTP.PIE) + Munitionskisten
Je Modell PIE 4 mit 2 Ebenen: Ebene 1 = Stellung (eigene Textur), Ebene 2 = Kisten (page-435-depot.png).
  A0BaBaAmmoDepotCon   (26.11. 20:16) Variante 2: Beton-Sechseck der Projekt-Moerserstellung (BLMRTPIT) + leicht vertiefte Kisten
Die Engine (modammo.cpp) erkennt alle an "AmmoDepot" im Namen. NACH depot.py und trench/pits.  depot2.py OUT"""
import sys, os, json, re
import numpy as np

OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ammobox as A
import depot as DP

BASE_STRUCTS = "/tmp/claude-0/cmp/base/structs"


def read_pie(path):
    """liefert (Textur, Punkte, Polygone[(a,b,c,uv6)]) mit normierten UVs"""
    s = open(path, encoding="latin-1").read()
    ver = int(re.search(r"PIE\s+(\d+)", s).group(1))
    tex = re.search(r"TEXTURE\s+\d+\s+(\S+)", s).group(1)
    lines = s.split("\n")
    pts, pol = [], []
    i = 0
    while i < len(lines):
        t = lines[i].split()
        if t and t[0] == "POINTS":
            n = int(t[1])
            for k in range(n):
                pts.append(tuple(map(float, lines[i + 1 + k].split()[:3])))
            i += n
        elif t and t[0] == "POLYGONS":
            n = int(t[1])
            for k in range(n):
                q = lines[i + 1 + k].split()
                cnt = int(q[1])
                idx = list(map(int, q[2:2 + cnt]))
                uv = list(map(float, q[2 + cnt:2 + 3 * cnt]))
                if ver == 2:
                    uv = [u / 256.0 for u in uv]
                for j in range(1, cnt - 1):   # Faecher in Dreiecke
                    pol.append((idx[0], idx[j], idx[j + 1], (uv[0], uv[1], uv[2 * j], uv[2 * j + 1], uv[2 * j + 2], uv[2 * j + 3])))
            i += n
            break
        i += 1
    return tex, pts, pol


def level_text(pts, pol, tex=None):
    o = []
    if tex:
        o.append("TEXTURE 0 %s" % tex)
    o.append("POINTS %d" % len(pts))
    o += ["\t%.3f %.3f %.3f" % p for p in pts]
    o.append("POLYGONS %d" % len(pol))
    for a, b, c, uv in pol:
        o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % ((a, b, c) + tuple(uv)))
    o += ["CONNECTORS 1", "\t0 0 0"]
    return o


# Wunsch 16.11. 18:03: Kisten im richtigen Verhaeltnis wie im alten grossen Depot (viele Kisten, Kiste ~ 1/4 der Depotbreite).
# Das neue Depot ist 1 Feld gross (statt 2x2) -> Kisten auf CS (36 %) verkleinert, dafuer wieder viele und auf Paletten.
CS = 0.25                       # Kistengroesse gegenueber dem Grundmodell (56 x 34 x 22)
# (17.11., Wunsch: "die kleinste Variante war die richtige") - ALLE Kisten (Depot, Kistenhaufen, Truemmer) so klein wie die einzelne
# Munitionskiste (ammobox.py MODEL_SCALE 0.25); vorher 0.36 -> die Haufen neben der Fabrik zeigten kurz groessere Kisten.
CS_OLD = 0.36                   # Massstab, fuer den die Lagelisten unten ausgelegt sind
CL = 26.5 * CS                  # zweite Lage: liegt direkt auf der unteren Kiste (beide auf Palettenhoehe gerechnet)


def crates(layout, seed, cs=CS, pallets=True):
    """layout in ENDGUELTIGEN Koordinaten (x, z, Drehung, y0, Art); die Kisten werden mit cs verkleinert."""
    rnd = np.random.RandomState(seed)
    m = A.Model()
    for (x, z, yaw, y0, kind) in layout:
        if pallets and y0 == 0:
            DP.pallet(m, x / cs, z / cs, yaw)
        DP.crate(m, x / cs, z / cs, yaw, y0 / cs + (4.0 if pallets else 0.5), kind, rnd)
    pts = [(x * cs, y * cs, z * cs) for (x, y, z) in m.pts]
    pol = [(a, b, c, (ua[0], ua[1], ub[0], ub[1], uc[0], uc[1])) for (a, b, c, ua, ub, uc) in m.pol]
    return pts, pol


# quadratische Sandsackstellung: Innenraum +-38
LAYOUT_SQ = [
    (-22, -27, 3, 0, "closed"), (0, -27, -2, 0, "closed"), (22, -27, 4, 0, "closed"),      # hintere Reihe
    (-21, -27, -3, CL, "closed"), (21, -27, 2, CL, "closed"),                             # zweite Lage
    (-29, -5, 91, 0, "closed"), (-29, 15, 88, 0, "closed"), (-29, 5, 90, CL, "closed"),   # links
    (29, -4, 90, 0, "open"), (29, 16, 93, 0, "closed"),                                   # rechts
    (-19, 28, 2, 0, "closed"), (-19, 28, -3, CL, "closed"), (19, 28, -2, 0, "closed"),     # vorne
    (0, 6, 14, 0, "open"),                                                                # Mitte
]
# sechseckige Stellung: Innenraum etwa +-31 (Flachseiten vorne/hinten)
LAYOUT_HX = [
    (-10, -20, 3, 0, "closed"), (11, -20, -4, 0, "closed"), (-10, -20, -2, CL, "closed"),
    (-24, 1, 90, 0, "closed"), (-24, 1, 87, CL, "open"),
    (24, 0, 92, 0, "closed"),
    (-9, 20, -3, 0, "closed"), (11, 20, 4, 0, "open"),
]
# Moerserstellung ohne Moerser (x1.15): Innenraum etwa Radius 30
LAYOUT_PIT = [
    (-11, -17, 2, 0, "closed"), (11, -17, -3, 0, "closed"), (0, -17, 1, CL, "closed"),
    (-21, 4, 88, 0, "closed"), (21, 3, 92, 0, "closed"), (21, 3, 90, CL, "open"),
    (-8, 18, -4, 0, "closed"), (9, 17, 3, 0, "open"),
]


# Beton-Sechseck der Projekt-Moerserstellung (BLMRTPIT): Boden-Sechseck flach bei x = +-28 (|z| <= 16), Spitzen bei z = +-33, Boden y=4.
# (26.11. 20:16) "nur leicht vertieft": Kisten ohne Paletten 1 Einheit in den Boden gesenkt (y0 = 3), einige gestapelt (ragen ueber den Rand)
CON_Y = 3.0
LAYOUT_CON = [
    (-8, -17, 3, CON_Y, "closed"), (8, -17, -4, CON_Y, "closed"), (-8, -17, -2, CON_Y + CL, "closed"), (8, -17, -1, CON_Y + CL, "closed"),
    (-20, 0, 90, CON_Y, "closed"), (-20, 0, 88, CON_Y + CL, "open"), (20, 1, 92, CON_Y, "closed"), (20, 1, 89, CON_Y + CL, "closed"),
    (-8, 17, -3, CON_Y, "closed"), (9, 16, 3, CON_Y, "closed"), (9, 16, 5, CON_Y + CL, "open"),
    (0, 0, 12, CON_Y, "closed"), (0, 0, 9, CON_Y + CL, "closed"),
]


def strip_mortar(pp, pl):
    """Wunsch 16.11.: Moerserstellung OHNE Moerser - alles in der Mitte (Radius < 24) entfernen"""
    import math
    keep = [t for t in pl if max(math.hypot(pp[i][0], pp[i][2]) for i in t[:3]) >= 24.0]
    used = sorted({i for t in keep for i in t[:3]})
    remap = {o: n for n, o in enumerate(used)}
    return [pp[i] for i in used], [(remap[a], remap[b], remap[c], uv) for (a, b, c, uv) in keep]

VARIANTS = [
    ("A0BaBaAmmoDepot", "Ammo Depot", "ammodepot.pie", os.path.join(OUT, "structs", "pitsq.pie"), 1.0, LAYOUT_SQ),
    ("A0BaBaAmmoDepotHex", "Ammo Depot (hex)", "ammodepothx.pie", os.path.join(OUT, "structs", "pithx.pie"), 1.0, LAYOUT_HX),
    ("A0BaBaAmmoDepotPit", "Ammo Depot (pit)", "ammodepotpit.pie", os.path.join(BASE_STRUCTS, "blbrmrtp.pie"), 1.15, LAYOUT_PIT),
]

if __name__ == "__main__":
    A.PAGE = DP.PAGE
    A.SZ = 256.0
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    base = dict(st["A0BaBaAmmoDepot"])
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
    for k, (sid, name, pie, src, scale, layout) in enumerate(VARIANTS):
        tex, pp, pl = read_pie(src)
        if sid == "A0BaBaAmmoDepotPit":
            pp, pl = strip_mortar(pp, pl)
        pp = [(x * scale, y * scale, z * scale) for (x, y, z) in pp]
        cp, cpol = crates(layout, 4360 + k)
        o = ["PIE 4", "TYPE 200", "TEXTURE 0 %s" % tex, "LEVELS 2", "LEVEL 1"]
        o += level_text(pp, pl)
        o.append("LEVEL 2")
        o += level_text(cp, cpol, DP.PAGE)
        open(os.path.join(OUT, "structs", pie), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
        e = dict(base)
        e.update({"id": sid, "name": name, "structureModel": [pie], "width": 1, "breadth": 1, "height": 1,
                  "hitpoints": 500, "buildPower": 120, "buildPoints": 110})
        st[sid] = e
        if sid not in res:
            res.append(sid)
        print("Munitionsdepot-Variante:", sid, pie, "Stellung", len(pl), "Dreiecke, Kisten", len(cpol))
    # (Wunsch 26.11. 20:16 "eine 2. Variante des Munitionsdepots machen (wie ich urspruenglich wollte), die Betonmoersergrube (vom Projekt)
    # dafuer benutzen (das Hexagon). Und darin, nur leicht vertieft, die Munition."): Projekt-Moerserstellung BLMRTPIT (Original-Sechseck,
    # Boden y=4, Rand y=14) ohne Moerser, die Kisten ohne Paletten auf dem Grubenboden, 1 Einheit eingesenkt
    tex, pp, pl = read_pie(os.path.join(BASE_STRUCTS, "blmrtpit.pie"))
    cp, cpol = crates(LAYOUT_CON, 4370, pallets=False)
    pie = "ammodepotcon.pie"
    o = ["PIE 4", "TYPE 200", "TEXTURE 0 %s" % tex, "LEVELS 2", "LEVEL 1"]
    o += level_text(pp, pl)
    o.append("LEVEL 2")
    o += level_text(cp, cpol, DP.PAGE)
    open(os.path.join(OUT, "structs", pie), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
    e = dict(base)
    e.update({"id": "A0BaBaAmmoDepotCon", "name": "Ammo Depot (concrete)", "structureModel": [pie], "width": 1, "breadth": 1, "height": 1,
              "hitpoints": 650, "armour": 18, "buildPower": 140, "buildPoints": 130})
    st["A0BaBaAmmoDepotCon"] = e
    if "A0BaBaAmmoDepotCon" not in res:
        res.append("A0BaBaAmmoDepotCon")
    print("Munitionsdepot Variante 2 (Beton-Sechseck):", pie, "Grube", len(pl), "Dreiecke, Kisten", len(cpol))
    # Kistenhaufen, die ein Lkw ablaedt (Wunsch 16.11. 16:18): 1-4 Kisten auf dem Boden, KEINE Sandsaecke, leicht zerstoerbar
    # (explodiert gewaltig, modcrates.cpp). Nicht baubar (nur durch Abladen). Dazu eine Einzelkiste als Truemmerstueck (ammocrate.pie).
    # Haufen im selben Kistenmassstab wie im Depot (je abgeladene Ladung 3 kleine Kisten)
    PILES = {1: [(-9, 0, 8, 0, "closed"), (10, 1, -5, 0, "closed"), (0, 0, 3, CL, "open")],
             2: [(-10, -8, 4, 0, "closed"), (11, -8, -6, 0, "closed"), (-10, 8, 2, 0, "closed"), (11, 8, -3, 0, "open"),
                 (0, -8, 1, CL, "closed"), (0, 8, -2, CL, "closed")],
             3: [(-11, -14, 4, 0, "closed"), (11, -14, -6, 0, "closed"), (-11, 0, 2, 0, "closed"), (11, 0, -3, 0, "closed"),
                 (-11, 14, 3, 0, "closed"), (11, 14, -2, 0, "open"), (0, -14, 1, CL, "closed"), (0, 0, -2, CL, "closed"), (0, 14, 2, CL, "closed")],
             4: [(-11, -21, 4, 0, "closed"), (11, -21, -6, 0, "closed"), (-11, -7, 2, 0, "closed"), (11, -7, -3, 0, "closed"),
                 (-11, 7, 3, 0, "closed"), (11, 7, -2, 0, "closed"), (-11, 21, 1, 0, "closed"), (11, 21, -1, 0, "open"),
                 (0, -21, 1, CL, "closed"), (0, -7, -2, CL, "closed"), (0, 7, 2, CL, "closed"), (0, 21, -2, CL, "closed")]}
    box = dict(st["A0BaBaAmmoBox"])
    for n, lay in PILES.items():
        k = CS / CS_OLD   # Haufen enger zusammenruecken (kleinere Kisten)
        lay = [(x * k, z * k, yaw, y0, kind) for (x, z, yaw, y0, kind) in lay]
        cp, cpol = crates(lay, 4400 + n)
        pie = "ammodrop%d.pie" % n
        o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % DP.PAGE, "LEVELS 1", "LEVEL 1"] + level_text(cp, cpol)
        open(os.path.join(OUT, "structs", pie), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
        e = dict(box)
        e.update({"id": "A0BaBaAmmoBoxDrop%d" % n, "name": "Dropped Ammo Crates (%d)" % n, "structureModel": [pie],
                  "hitpoints": 45 + 10 * n, "armour": 2, "thermal": 1, "infantryBuildable": False, "buildPoints": 1, "buildPower": 0})
        st[e["id"]] = e
    cp, cpol = crates([(0, 0, 0, -11 * CS, "closed")], 4409, pallets=False)   # fliegende Kiste (Truemmer) im selben Massstab
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % DP.PAGE, "LEVELS 1", "LEVEL 1"] + level_text(cp, cpol)
    open(os.path.join(OUT, "structs", "ammocrate.pie"), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
    print("Kistenhaufen A0BaBaAmmoBoxDrop1-4 + ammocrate.pie")
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
