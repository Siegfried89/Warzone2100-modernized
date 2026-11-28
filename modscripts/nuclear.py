"""nuclear.py OUT - Wunsch 17.11. 21:13/21:17: Atomkraftwerk als dritte Energiequelle (Tier 1 Oel, Tier 2 Solar, Tier 3 Atom - "Atom gibt am
meisten und stetigsten"). "Wir machen das Atomkraftwerk einfach schon so komplett: 2 Kuehltuerme daneben und diese modulartigen Kuppeln der
normalen Fraktionsfabriken daneben. Dann das Ganze etwas verkleinern." Uran kommt aus dem Bergbau im Untergrund.
 - structs/modnuclear.pie: WZ-Atomkraftwerk (Kampagnen-Kulisse minuke.pie) + 2 grosse Kuehltuerme (micoolbig.pie) + 2 Kuppeln der
   Fabrik-Module (factory_module1.pie), alles verkleinert auf 2 x 2 Felder. Anschluesse 0/1 = Oberkante der Kuehltuerme (die Engine laesst
   dort weissen Dampf aufsteigen, solange das Kraftwerk laeuft). Textur page-1328-nuclear.png (page-10 + page-34 nebeneinander).
 - (19.11.) Uranbergwerk entfernt: Uran kommt von den Harvestern an den Lavafeldern im Untergrund (cnc3units.py, Engine modlava).
 - Bauwerk A0NuclearPlant, Forschung R-Struc-NuclearPlant. Engine: modnuke."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
B = "/tmp/claude-0/cmp/base"
TEXSRC = ["/home/claude/w/tex/texpages", os.path.join(OUT, "texpages")]
ST = os.path.join(OUT, "stats"); SD = os.path.join(OUT, "structs"); TP = os.path.join(OUT, "texpages")
os.makedirs(SD, exist_ok=True)
PAGE = "page-1328-nuclear.png"

def texpath(n):
    for d in TEXSRC:
        p = os.path.join(d, n)
        if os.path.exists(p): return p
    raise SystemExit("Textur fehlt: " + n)

def load(path):
    L = open(path, encoding="latin-1").read().split("\n")
    pts, polys, page, ver, tw, th, mode, lvl = [], [], None, 3, 256.0, 256.0, 0, 0
    for l in L:
        t = l.split()
        if not t: continue
        if t[0] == "PIE": ver = int(t[1])
        if t[0] == "TEXTURE" and page is None:
            page = t[2]
            if len(t) >= 5 and float(t[3]) > 0: tw, th = float(t[3]), float(t[4])
        if t[0] == "LEVEL": lvl += 1
        if lvl > 1: break
        if t[0] == "POINTS": mode = 1; continue
        if t[0] == "POLYGONS": mode = 2; continue
        if t[0] in ("CONNECTORS", "NORMALS", "ANIMOBJECT", "LEVELS", "TCMASK", "SPECULARMAP", "NORMALMAP"): mode = 0
        if mode == 1 and len(t) == 3: pts.append([float(x) for x in t])
        elif mode == 2:
            fl = int(t[0], 16); n = int(t[1]); idx = [int(x) for x in t[2:2 + n]]; rest = t[2 + n:]
            if fl & 0x4000: rest = rest[4:]
            uv = [float(x) for x in rest[:2 * n]]
            if ver < 3: uv = [uv[k] / (tw if k % 2 == 0 else th) for k in range(len(uv))]
            polys.append((idx, [(uv[2 * k], uv[2 * k + 1]) for k in range(n)]))
    return np.array(pts), polys, page

# ---------------------------------------------------------------- Textur: page-10 (links) + page-34 (rechts), je 1024 x 1024
A = Image.open(texpath("page-10-laboratories.png")).convert("RGB").resize((1024, 1024))
Bp = Image.open(texpath("page-34-buildings.png")).convert("RGB").resize((1024, 1024))
pg = Image.new("RGB", (2048, 1024)); pg.paste(A, (0, 0)); pg.paste(Bp, (1024, 0))
pg.save(os.path.join(TP, PAGE))
UV = {"page-10-laboratories.png": lambda u, v: (u * 0.5, v), "page-34-buildings.png": lambda u, v: (0.5 + u * 0.5, v)}

# Wunsch 21:35: nur EIN Kuehlturm im Grundbau; der zweite kommt nach Forschung als Ausbau (wie ein Modul) dazu -> A0NuclearPlant2
TOWER_S = 0.36
TOWERS = [(64.0, -62.0), (64.0, 62.0)]
top = 286.715 * TOWER_S

def build(ntowers, name):
    pts, tris = [], []
    def add(path, scale, offset, keep=None):
        p, polys, page = load(path)
        f = UV[page]
        for idx, uv in polys:
            if keep is not None and not keep(p[idx]): continue
            base = len(pts)
            for i in idx: pts.append(tuple(p[i] * scale + np.array(offset)))
            for a in range(1, len(idx) - 1):
                tris.append(([base, base + a, base + a + 1], [f(*uv[0]), f(*uv[a]), f(*uv[a + 1])]))
    # Reaktorgebaeude links (190 x 258 -> x0,5), Kuehltuerme rechts (Durchmesser 260, Hoehe 287 -> x0,36), zwei Kuppeln vorn/hinten links
    add(os.path.join(B, "features/minuke.pie"), 0.5, (-58, 0, 0))
    for tx, tz in TOWERS[:ntowers]:
        add(os.path.join(B, "features/micoolbig.pie"), TOWER_S, (tx, 0, tz))
    dome = lambda q: q[:, 0].mean() < -60
    for dz in (-100.0, 100.0):
        # Kuppel-Mitte im Original bei (x -118, z 136) -> nach (x -58, z dz) verschieben, Massstab 0,6
        add(os.path.join(B, "structs/factory_module1.pie"), 0.6, (-58 + 118 * 0.6, 0, dz - 136 * 0.6), keep=dome)
    out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    out += ["\t%.3f %.3f %.3f" % p for p in pts]
    out.append("POLYGONS %d" % len(tris))
    for tri, uv in tris:
        out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
    out.append("CONNECTORS %d" % ntowers)
    out += ["\t%d %d %d" % (tx, tz, int(top)) for tx, tz in TOWERS[:ntowers]]       # Datei: x, z, Hoehe
    open(os.path.join(SD, name), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    P_ = np.array(pts)
    print("Atomkraftwerk: structs/%s (%d Kuehltuerme, %d Punkte, %d Dreiecke), Ausdehnung %s .. %s" % (name, ntowers, len(pts), len(tris), P_.min(0).round(), P_.max(0).round()))
build(1, "modnuclear.pie")
build(2, "modnuclear2.pie")

# (19.11. "Du kannst deine Uranmine komplett und alles was dazu gehoert rausloeschen") Uranbergwerk entfernt - Uran schuerfen jetzt die
# Harvester (cnc3units.py) an den Lavafeldern im Untergrund (Engine modlava/modnuke).

# ---------------------------------------------------------------- Bauwerke + Forschung
sp = os.path.join(ST, "structure.json"); Sx = json.load(open(sp, encoding="utf-8"))
base = Sx["A0PowerPole"]
n = copy.deepcopy(base)
n.update({"id": "A0NuclearPlant", "name": "Nuclear Power Plant", "type": "GENERIC", "structureModel": ["modnuclear.pie"], "width": 2, "breadth": 2,
          "height": 3, "hitpoints": 3200, "buildPoints": 5000, "buildPower": 1200, "armour": 20, "thermal": 20, "strength": "BUNKER"})
for s in (n,):
    for k in ("requiresPower", "incomeProvide", "storageProvide"):
        s.pop(k, None)
n2 = copy.deepcopy(n)
n2.update({"id": "A0NuclearPlant2", "name": "Nuclear Plant: 2nd Cooling Tower", "structureModel": ["modnuclear2.pie"], "hitpoints": 3800,
           "buildPoints": 1600, "buildPower": 450})
Sx["A0NuclearPlant"] = n; Sx["A0NuclearPlant2"] = n2
Sx.pop("A0UraniumMine", None)
json.dump(Sx, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); R = json.load(open(rp, encoding="utf-8"))
pre = [x for x in ("R-Struc-PowerModuleMk1", "R-Sys-Engineering01") if x in R][:1]
R["R-Struc-NuclearPlant"] = {"iconID": "IMAGE_RES_POWERTECH", "id": "R-Struc-NuclearPlant", "name": "Nuclear Power", "requiredResearch": pre,
                             "researchPoints": 6000, "researchPower": 500, "resultStructures": ["A0NuclearPlant"], "statID": "A0NuclearPlant"}
R["R-Struc-NuclearCooling"] = {"iconID": "IMAGE_RES_POWERTECH", "id": "R-Struc-NuclearCooling", "name": "Nuclear Plant: 2nd Cooling Tower",
                                "requiredResearch": ["R-Struc-NuclearPlant"], "researchPoints": 3500, "researchPower": 300,
                                "resultStructures": ["A0NuclearPlant2"], "statID": "A0NuclearPlant2"}
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
# zweiter Kuehlturm = Ausbau (Engine modupgrade): darf nur auf ein eigenes, fertiges Atomkraftwerk gesetzt werden und ersetzt es beim Baubeginn
_up = os.path.join(ST, "structupgrades.json")
_ups = json.load(open(_up, encoding="utf-8")) if os.path.exists(_up) else {}
_ups["A0NuclearPlant2"] = "A0NuclearPlant"
json.dump(_ups, open(_up, "w", encoding="utf-8"), indent="\t")
print("Bauwerke A0NuclearPlant (2x2); Forschung R-Struc-NuclearPlant nach %s (Uran: Harvester, cnc3units.py)" % pre[:1])
# Kampagne: Forschung freigeben (im Gefecht ist alles freigegeben), auch fuer das Raketensilo
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { enableResearch("%s", P); } catch (e) {}   // %s\n' % (r, c) for r, c in (("R-Struc-NuclearPlant", "Atomkraftwerk (17.11.)"), ("R-Struc-NuclearCooling", "2. Kuehlturm (17.11.)"), ("R-Sys-RocketSilo", "Raketensilo (17.11.)")) if r in R)
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
