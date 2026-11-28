"""gdiart.py OUT -> GDI-Artillerie-Cyborg (Wunsch 7, Cyborg-Variante): Geschuetz-Supercyborg (Torso cy_hpvcn) mit drei grossen Rohren (normale WZ-Kanone, cy_can) in einer Reihe oben
(Mitte + links + rechts) und Rueckstoss (Waffen-Rueckstoss der Engine, recoilValue). Waffe CyborgGDIArtillery (Mörser-Artillerie, indirekt), Schablone
CyborgGDIArtillery-Grd (Rumpf CyborgHeavyBody, Beine CyborgLegs). Zweite Variante mit Walker-Beinen folgt spaeter."""
import sys, os, json, copy, re
OUT = sys.argv[1]
src = os.path.join(OUT, "components", "weapons", "cy_hpvcn.pie")
t = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
def sect(name):
    i = next(k for k, l in enumerate(t) if l.startswith(name))
    n = int(t[i].split()[1]); return i, n
ip, np_ = sect("POINTS"); pts = [tuple(float(v) for v in t[ip + 1 + k].split()[:3]) for k in range(np_)]
il, nl = sect("POLYGONS"); pol = [t[il + 1 + k].split() for k in range(nl)]
BARREL_PTS = list(range(0, 8)); BARREL_POL = list(range(0, 10))      # Punkte 0-7 / Flaechen 0-9 = Rohr (Mitte, nach -z)
torso_idx = [i for i in range(np_) if i not in BARREL_PTS]
remap = {old: new for new, old in enumerate(torso_idx)}
newpts = [pts[i] for i in torso_idx]
newpol = []
for k, p in enumerate(pol):
    if k in BARREL_POL: continue
    c = int(p[1]); idx = [remap[int(x)] for x in p[2:2 + c]]
    newpol.append(p[:2] + [str(i) for i in idx] + p[2 + c:])
# (18.11. 19:09) "Die Walker-Artillerie-Kanonen sollen der GDI-Walker-Artillerie (C&C3 Juggernaut) entsprechen ... Unsere Rohre sind kurz
# und stummelig ... man kann sehr gut die mittleren Panzerkanonenrohre dafuer nehmen, die passen am besten dazu und zum Massstab."
# Die drei Rohre sind jetzt das Rohr der mittleren WZ-Panzerkanone (gnmcan.pie: Punkte 0-7, Flaechen 0-9) im Massstab 1:1 im Querschnitt,
# 1,15-fach lang, nebeneinander in einer Reihe oben auf dem Kanonenblock. Vorn behalten sie die etwas dickere blaue Muendung
# (Antwort 17:52). Beim Feuern schwenkt die Engine den ganzen Block in den Steilfeuer-Winkel (modgdiart.cpp).
can = open(os.path.join(OUT, "components", "weapons", "gnmcan.pie"), encoding="latin-1").read().replace("\r", "").split("\n")
def sect2(lines, name):
    i = next(k for k, l in enumerate(lines) if l.startswith(name))
    return i, int(lines[i].split()[1])
cp, cnp = sect2(can, "POINTS"); cpts = [tuple(float(v) for v in can[cp + 1 + k].split()[:3]) for k in range(cnp)]
cl, cnl = sect2(can, "POLYGONS"); cpol = [can[cl + 1 + k].split() for k in range(cnl)]
assert cnp == 8 and cnl == 10 and [cpts[k] for k in (0, 1, 2, 3)] == [(0, 1, -30.5), (2.5, 3.5, -30.5), (0, 6, -30.5), (-2.5, 3.5, -30.5)], \
    "gnmcan.pie: Rohr hat sich veraendert"
AXY = 4.3                    # Rohrachse ueber dem Waffen-Anschlusspunkt (Reihe oben auf dem Block, nicht im Gesicht)
ZB = -3.0                    # Rohrende (Verschluss) liegt im Kanonenblock
SXY, SL = 1.0, 1.15          # Querschnitt 1:1 wie am Panzer, Laenge etwas laenger (C&C3: lange Rohre)
PX = 0.9                     # Reihenmitte (wie bisher)
DXS = (-5.4, 0.0, 5.4)       # nebeneinander, ohne Ueberlappung (Rautenbreite 5)
def place(x, y, z):
    return (x * SXY + PX, (y - 3.5) * SXY + AXY, (z + 10.0) * SL + ZB)
MZ_K, MZ_FRONT, MZ_BACK = 1.3, -30.9, -25.3        # dickere Muendung: vorn ueber das blaue Band (gnmcan-Einheiten)
MZ_C = (0.0, 3.5)
def muzzle_pts():
    ring = [cpts[i][:2] for i in (0, 1, 2, 3)]
    return [(MZ_C[0] + (x - MZ_C[0]) * MZ_K, MZ_C[1] + (y - MZ_C[1]) * MZ_K, z) for z in (MZ_FRONT, MZ_BACK) for (x, y) in ring]
# Flaechen wie beim Rohr (vorn 0-3, hinten 4-7), UV in Pixeln der 256er Seite: Seiten auf dem blauen Band (v 59-65), Vorderscheibe = Muendung
MZ_POL = [((3, 2, 1), (16, 64, 12, 64, 12, 60)), ((3, 1, 0), (16, 64, 12, 60, 16, 60)),
          ((0, 1, 5), (6, 65, 12, 65, 12, 59)), ((0, 5, 4), (6, 65, 12, 59, 6, 59)),
          ((1, 2, 6), (6, 65, 12, 65, 12, 59)), ((1, 6, 5), (6, 65, 12, 59, 6, 59)),
          ((2, 3, 7), (6, 65, 12, 65, 12, 59)), ((2, 7, 6), (6, 65, 12, 59, 6, 59)),
          ((3, 0, 4), (6, 65, 12, 65, 12, 59)), ((3, 4, 7), (6, 65, 12, 59, 6, 59)),
          ((5, 6, 7), (6, 61, 12, 61, 12, 63)), ((4, 5, 7), (6, 61, 12, 63, 6, 63))]
for dx in DXS:
    base = len(newpts)
    for (x, y, z) in cpts:
        q = place(x, y, z); newpts.append((q[0] + dx, q[1], q[2]))
    for p in cpol:
        c = int(p[1]); idx = [base + int(x) for x in p[2:2 + c]]
        uv = ["%.6f" % (float(v) / 256.0) for v in p[2 + c:2 + c + 2 * c]]
        newpol.append(p[:2] + [str(i) for i in idx] + uv)
    base = len(newpts)
    for x, y, z in muzzle_pts():
        q = place(x, y, z); newpts.append((q[0] + dx, q[1], q[2]))
    for idx, uv in MZ_POL:
        newpol.append(["200", "3"] + [str(base + i) for i in idx] + ["%.6f" % (v / 256.0) for v in uv])
MUZZLE_Z = place(0, 3.5, -30.5)[2]
out = t[:ip] + ["POINTS %d" % len(newpts)] + ["\t%.4f %.4f %.4f" % q for q in newpts] + ["POLYGONS %d" % len(newpol)] + ["\t" + " ".join(p) for p in newpol] + ["CONNECTORS 1", "\t%d %d %d" % (round(PX), round(MUZZLE_Z), round(AXY)), ""]
# Kopf bis LEVEL 1 uebernehmen (t[:ip] enthaelt PIE/TYPE/TEXTURE/LEVELS/LEVEL)
open(os.path.join(OUT, "components", "weapons", "cy_gdiart.pie"), "w", encoding="latin-1", newline="").write("\n".join(out))

# ---------------------------------------------------------------- Stuetzen (18.11. 19:09: "halten zum Feuern - Stuetzklappen an den Beinen
# fahren aus - Torso hebt sich leicht - Kanonenrohre gehen nach oben in den Steilfeuermodus"). Je Bein zwei Hydraulikstuetzen (vorn/hinten
# schraeg nach aussen), die die Engine beim Verankern ausfaehrt (modgdiart.cpp): Zylinder (dunkel) am Bein, Kolben (hell) faehrt heraus,
# Fussplatte liegt flach auf dem Boden. WZ-Texturen der Panzerkanone (page-17): dunkles und helles Rohr-Grau.
def box(x0, x1, y0, y1, z0, z1, uv):
    """Quader mit nach aussen zeigenden Flaechen (WZ-Umlaufsinn), uv = (u0, v0, u1, v1) in Pixeln der 256er Seite"""
    P = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    quads = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    u0, v0, u1, v1 = uv
    tris = []
    for q in quads:
        for tri in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
            a, b, cc = (P[i] for i in tri)
            n = [(b[1] - a[1]) * (cc[2] - a[2]) - (b[2] - a[2]) * (cc[1] - a[1]),
                 (b[2] - a[2]) * (cc[0] - a[0]) - (b[0] - a[0]) * (cc[2] - a[2]),
                 (b[0] - a[0]) * (cc[1] - a[1]) - (b[1] - a[1]) * (cc[0] - a[0])]
            m = [(a[k] + b[k] + cc[k]) / 3 - c[k] for k in range(3)]
            if sum(n[k] * m[k] for k in range(3)) < 0: tri = (tri[0], tri[2], tri[1])
            tris.append(tri)
    uvs = [(u0, v0), (u1, v0), (u1, v1)]
    return P, [(t, [(u0, v0), (u1, v0), (u1, v1)] if k % 2 == 0 else [(u0, v0), (u1, v1), (u0, v1)]) for k, t in enumerate(tris)]

def write_parts(name, parts):
    pts, pols = [], []
    for P, T in parts:
        b = len(pts); pts += P
        for t, uv in T:
            pols.append("\t200 3 %d %d %d %s" % (b + t[0], b + t[1], b + t[2], " ".join("%.6f %.6f" % (u / 256.0, v / 256.0) for u, v in uv)))
    txt = ["PIE 3", "TYPE 200", "TEXTURE 0 page-17-droid-weapons.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    txt += ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS %d" % len(pols)] + pols + [""]
    open(os.path.join(OUT, "components", "weapons", name), "w", encoding="latin-1", newline="").write("\n".join(txt))

DARK = (6.3, 50.0, 6.9, 56.0)      # dunkles Rohr-Grau
LIGHT = (8.5, 50.0, 10.5, 56.0)    # helles Rohr-Grau (blanker Kolben)
# Zylinder: Gelenkkopf oben, Rohr nach unten (lokales -y), Laenge 7.5
write_parts("modgdistrut_c.pie", [box(-1.55, 1.55, -7.5, 0.0, -1.55, 1.55, DARK), box(-2.0, 2.0, -1.2, 0.9, -2.0, 2.0, DARK), box(-1.8, 1.8, -7.9, -7.3, -1.8, 1.8, LIGHT)])
# Kolben: duenn, Laenge 7.5 (faehrt aus dem Zylinder)
write_parts("modgdistrut_p.pie", [box(-0.9, 0.9, -7.5, 0.0, -0.9, 0.9, LIGHT)])
# Fussplatte: flach, Mitte = Auflagepunkt, Unterseite auf y=0
write_parts("modgdistrut_f.pie", [box(-2.6, 2.6, 0.0, 0.8, -2.6, 2.6, DARK), box(-1.2, 1.2, 0.8, 1.7, -1.2, 1.2, LIGHT)])

sp = os.path.join(OUT, "stats", "weapons.json"); W = json.load(open(sp, encoding="utf-8"))
w = copy.deepcopy(W["Mortar1Mk1"])
w.update({"id": "CyborgGDIArtillery", "name": "GDI Artillery Cannon", "model": "cy_gdiart.pie", "mountModel": "Cybody.pie", "designable": 0,
          "damage": 85, "radiusDamage": 55, "radius": 48, "firePause": 90, "longRange": 1536, "shortRange": 768, "minRange": 128,
          "recoilValue": 220, "weight": 400, "hitpoints": 60, "buildPower": 120, "buildPoints": 500})
W["CyborgGDIArtillery"] = w
json.dump(W, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
# (26.11. 22:35) keine Vorlage, kein Forschungs-Ergebnis, keine Freischaltung mehr: der GDI-Artillerie-Cyborg ist durch den Juggernaut ersetzt.
# Die Waffe dient juggernaut.py nur als Werte-Vorlage (danach loescht juggernaut.py Waffe und Modell); die Stuetzen modgdistrut_* bleiben.
print("GDI-Artillerie-Cyborg: %d Punkte, %d Flaechen" % (len(newpts), len(newpol)))
