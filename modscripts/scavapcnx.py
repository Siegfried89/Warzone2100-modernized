"""scavapcnx.py OUT - (Wunsch 22.11. 23:41) Scav-Mannschaftstransporter aus dem Vanilla-"Scavenger Nexus Tank" (Mehrspieler, scavnexus.pie,
das schwarze Auto): "Neu texturieren in Scav, wie du es mit dem Fass-Truck gemacht hast. Die Box hinten hoeher machen und mit der Textur
des Gegengewichts des Krans texturieren. Und hinten die Ladeflaeche um ein Rad laenger."
 - Das Nexus-Auto ist eine abgedunkelte Fassung des Vanilla-Krantransporters (gleiche Texturanordnung auf page-4-scav wie auf
   page-2-crane): mit der Kran-Seite (gelbes Fuehrerhaus, Raeder) wird es wieder ein gelber Scav-Lkw.
 - Box: 10 hoeher, Textur = Gegengewicht des Vanilla-Baukrans (features/micrane.pie, Seite page-7-barbarians-arizona: Seiten 152,451-208,509
   und 499,229-560,296, Deckel 96,451-153,509).
 - Ladeflaeche und Box hinten um einen Radabstand (17,9) laenger, dazu eine dritte Hinterachse.
 - Neue Texturseite page-1411-scavapcnx.png (links die Kran-Seite, rechts die Gegengewicht-Kacheln).
 - Rumpf ScavAPCNexus (Kennung "ScavAPC..." = Schuetzenpanzer der Engine modapc: 8 Infanteristen im Laderaum), Raeder im Modell
   (Laufwerk BaBaProp), schweres MG oben auf der Box wie der Halbketten-Transporter; Vorlage ScavAPCNexus, ab Spielbeginn baubar.
scavapcnx.py OUT"""
import sys, os, json, copy
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); CB = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
BASE = "/tmp/claude-0/cmp"
SRC = os.path.join(BASE, "mp", "components", "bodies", "scavnexus.pie")
PAGE = "page-1411-scavapcnx.png"
RAISE = 10.0
AXLE = 17.9

L = open(SRC, encoding="latin-1").read().replace("\r", "").split("\n")
i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
P = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)])
j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
pol = []
for k in range(m):
    p = L[j + 1 + k].split(); nv = int(p[1]); idx = list(map(int, p[2:2 + nv]))
    uv = [(float(p[2 + nv + 2 * q]), float(p[3 + nv + 2 * q])) for q in range(nv)]
    pol.append([idx, uv])

# Teile (zusammenhaengende Flaechen)
par = list(range(n))
def f(x):
    while par[x] != x: par[x] = par[par[x]]; x = par[x]
    return x
for idx, _ in pol:
    for a in idx[1:]: par[f(a)] = f(idx[0])
parts = {}
for k, (idx, _) in enumerate(pol):
    parts.setdefault(f(idx[0]), [set(), []]); parts[f(idx[0])][0].update(idx); parts[f(idx[0])][1].append(k)

def box_of(vs): Q = P[list(vs)]; return Q.min(0), Q.max(0)
box_part = bed_parts = None; rear_wheels = []
zmax_all = P[:, 2].max()
for r, (vs, ps) in parts.items():
    lo, hi = box_of(vs)
    if hi[0] - lo[0] > 30 and hi[1] > 30: box_part = r                       # grosse Box auf der Ladeflaeche
    elif hi[2] > zmax_all - 3 and lo[1] < 1 and hi[0] - lo[0] < 8: rear_wheels.append(r)   # hinterste Raeder
bed_vs = set()
for r, (vs, ps) in parts.items():
    lo, hi = box_of(vs)
    if r != box_part and lo[2] > -10 and hi[2] > 40 and lo[1] > 5 and hi[0] - lo[0] > 20: bed_vs |= vs   # Ladeflaeche + Bordwaende

# ---- Texturseite: links Kran-Seite (256), rechts Gegengewicht-Kacheln
crane = Image.open(os.path.join(BASE, "base", "texpages", "page-2-crane.png")).convert("RGBA").resize((512, 512), Image.LANCZOS)
cw = Image.open(os.path.join(BASE, "base", "texpages", "page-7-barbarians-arizona.png")).convert("RGBA")
page = Image.new("RGBA", (1024, 512), (0, 0, 0, 255))
page.paste(crane, (0, 0))
TILES = {"side": (152, 451, 208, 509), "side2": (499, 229, 560, 296), "top": (96, 451, 153, 509)}
TPOS = {"side": (512, 0), "side2": (768, 0), "top": (512, 256)}
for k, (x0, y0, x1, y1) in TILES.items():
    page.paste(cw.crop((x0, y0, x1, y1)).resize((256, 256), Image.LANCZOS), TPOS[k])
os.makedirs(TP, exist_ok=True)
page.save(os.path.join(TP, PAGE))
def tile_uv(name, s, t):
    """s,t in 0..1 innerhalb der Kachel -> UV auf der neuen Seite (1024 x 512)"""
    x0, y0 = TPOS[name]
    return ((x0 + 2 + s * 252) / 1024.0, (y0 + 2 + t * 252) / 512.0)

# ---- Geometrie: Box hoeher, Box + Ladeflaeche hinten laenger, dritte Hinterachse
P2 = P.copy()
bvs = parts[box_part][0]
blo, bhi = box_of(bvs)
for v in bvs:
    if P[v, 1] > bhi[1] - 0.5: P2[v, 1] += RAISE
    if P[v, 2] > bhi[2] - 0.5: P2[v, 2] += AXLE
for v in bed_vs:
    if P[v, 2] > zmax_all - 6: P2[v, 2] += AXLE
newP = list(map(list, P2)); newpol = []
for k, (idx, uv) in enumerate(pol):
    newpol.append([idx, [(u / 2.0, v) for (u, v) in uv]])        # Kran-Seite liegt links (halbe Breite)
for r in rear_wheels:                                             # dritte Hinterachse: hinterste Raeder kopieren, einen Radabstand weiter
    vs, ps = parts[r]
    remap = {}
    for v in sorted(vs):
        remap[v] = len(newP); q = list(P2[v]); q[2] += AXLE; newP.append(q)
    for k in ps:
        idx, uv = pol[k]
        newpol.append([[remap[a] for a in idx], [(u / 2.0, v) for (u, v) in uv]])
# Box-Flaechen: Gegengewicht-Textur, je Flaeche nach ihrer Lage gestreckt
NP = np.array(newP)
for k in parts[box_part][1]:
    idx, _ = newpol[k]
    Q = NP[idx]
    nrm = np.cross(Q[1] - Q[0], Q[2] - Q[0]); nrm = nrm / (np.linalg.norm(nrm) + 1e-9)
    lo, hi = NP[list(bvs)].min(0), NP[list(bvs)].max(0)
    rel = (Q - lo) / np.maximum(hi - lo, 1e-6)
    if abs(nrm[1]) > 0.7:   name, s, t = "top", rel[:, 0], rel[:, 2]
    elif abs(nrm[0]) > 0.7: name, s, t = "side", rel[:, 2], 1 - rel[:, 1]
    else:                   name, s, t = "side2", rel[:, 0], 1 - rel[:, 1]
    newpol[k][1] = [tile_uv(name, s[q], t[q]) for q in range(len(idx))]

conn = [l for k2, l in enumerate(L) if k2 > 0 and L[k2 - 1].startswith("CONNECTORS")]
cx, cz, cy = map(float, conn[0].split()) if conn else (0.0, 20.0, 38.0)
cy += RAISE
o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(newP)]
o += ["\t%.3f %.3f %.3f" % tuple(q) for q in newP]
o.append("POLYGONS %d" % len(newpol))
for idx, uv in newpol:
    o.append("\t200 %d %s %s" % (len(idx), " ".join(map(str, idx)), " ".join("%.6f %.6f" % c for c in uv)))
o += ["CONNECTORS 1", "\t%d %d %d" % (round(cx), round(cz + AXLE / 2), round(cy))]
os.makedirs(CB, exist_ok=True)
open(os.path.join(CB, "scavapcnx.pie"), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")

# ---- Werte
J = lambda nm: json.load(open(os.path.join(ST, nm + ".json"), encoding="utf-8"))
def Wj(nm, d): json.dump(d, open(os.path.join(ST, nm + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, T = J("body"), J("templates")
src_b = B.get("ScavNEXUSbody") or B.get("ScavAPC")
b = copy.deepcopy(B.get("ScavAPC") or src_b)
b.update({"id": "ScavAPCNexus", "name": "APC Truck", "model": "scavapcnx.pie", "class": "Babas", "designable": 1, "weaponSlots": 1})
b.pop("propulsionExtraModels", None)
ext = NP.max(0) - NP.min(0)
b["headlight"] = [round(ext[0] / 2 * 0.55, 2), 12.0, round(NP[:, 2].min(), 2)]
B["ScavAPCNexus"] = b
T["ScavAPCNexus"] = {"available": True, "body": "ScavAPCNexus", "id": "ScavAPCNexus", "name": "APC Truck", "propulsion": "BaBaProp",
                     "type": "DROID", "weapons": ["BabaHeavyMG"]}
Wj("body", B); Wj("templates", T)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "ScavAPCNexus" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { makeComponentAvailable("ScavAPCNexus", P); makeComponentAvailable("BaBaProp", P); makeComponentAvailable("BabaHeavyMG", P); } catch (e) {}   // Lkw-Schuetzenpanzer aus dem Nexus-Auto (22.11. 23:41)\n', 1)
    open(M, "w", encoding="utf-8").write(js)
print("Scav-Lkw-Transporter ScavAPCNexus: L%.0f B%.0f H%.0f, Box +%.0f hoeher, %d Hinterraeder dazu (Seite %s)" % (ext[2], ext[0], ext[1], RAISE, len(rear_wheels), PAGE))
