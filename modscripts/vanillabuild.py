"""vanillabuild.py OUT - (Wunsch 22.11. 20:50) Vanilla-Kartengebaeude als baubare Bauwerke - nur Vanilla-Modelle, nichts Eigenes:
 - "210 Wrecked Building" (Mibuil17, 2x2) und "187 Old Factory" (mifactry, 2x2) - vorerst ohne Aufgabe (21:53).
 - "170 Hut" (BarbHUT, blbrhut1) - nur fuer die Scavengers, "186 Oil Tower" (mioiltow), Labore 177/178/179 (Heavy Weapons / Indirect
   Weapons / Laser Optics Lab; im Mod halbierte Modelle -> 1 Feld) - vorerst ohne Aufgabe, zum Ansehen im Spiel.
 - Siedlungen (Engine modsettle): je Kartensatz ein Eintrag im Baumenue, gebaut einzeln/als Linie/als Feld (Strg + Ziehen); die Engine setzt
   abwechselnd die Haeuser ein (nie zwei gleiche nebeneinander, alle kommen dran):
     Wueste  A0SettleDesert (1 Feld): 191-199 Ruin1/Ruin10/Ruin3..Ruin9, 224 miruin2, 210 Wrecked Building 17, 206 Water Building 3
     Winter  A0SettleWinter (1 Feld): 180-184 LogCabin1..5
     Stadt   A0SettleCity  (2x2):     216-223 Hochhaeuser building1/10/11/12/2/3/7/8, 204/205 Water Building 1/2
   Varianten "A0SettleV-<D|W|C>-<Merkmal>" mit Modell und Grundflaeche des Merkmals (wie im Mod, Hochhaeuser verkleinert, hoechstens 2x2).
   Freigeschaltet wird nur die Siedlung des gespielten Kartensatzes (tilesetType).
 - Abrissfahrzeug (WreckerTruck: WreckBall auf B2crane2, Ketten) ab Spielbeginn baubar (Wunsch 22.11. 21:19 "ja").
 - Ruinen ModRuin_<B>x<T> (Engine modruin): "171 Ruined Factory" (blfactrd) in der Grundflaeche jedes zerstoerten Bauwerks, 15 Minuten,
   Baufahrzeug + Rechtsklick = altes Bauwerk wieder aufbauen.
   Dazu der schwarze Rauch: effects/fxsmokeblk.pie = Vanilla-Rauch (fxsmoke) mit abgedunkelter Kopie der Effektseite (page-1397-blacksmoke).
NACH modsetup.py.   vanillabuild.py OUT"""
import sys, os, json
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
BASE = "/tmp/claude-0/cmp/base"
S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
F = json.load(open(os.path.join(ST, "features.json"), encoding="utf-8"))
proto = S["A0BaBaOilStore"]


def struct(sid, name, model, w, b, hp, power, points, height=2, typ="GENERIC"):
    s = dict(proto)
    s.update({"id": sid, "name": name, "structureModel": [model.lower()], "width": w, "breadth": b, "type": typ, "hitpoints": hp,
              "armour": 10, "thermal": 8, "buildPower": power, "buildPoints": points, "strength": "MEDIUM", "height": height})
    s.pop("baseModel", None)
    S[sid] = s


# --- einzelne Gebaeude
struct("A0BaBaHut", "Hut", F["BarbHUT"]["model"], 1, 1, 450, 25, 120, 1)
struct("A0OilTowerV", "Oil Tower", F["OilTower"]["model"], 1, 1, 700, 60, 250, 2)
for sid, fid, name in (("A0LabHeavyWeapons", "Heavywepslab", "Heavy Weapons Lab"), ("A0LabIndirect", "Indirectlab", "Indirect Weapons Lab"),
                       ("A0LabLaserOptics", "Laseropticslab", "Laser Optics Lab")):
    struct(sid, name, F[fid]["model"], 1, 1, 900, 80, 300, 2)
# (Wunsch 22.11. 21:53 "Wohnhaus = 210 Wrecked Building und 287 [= 187] Old Factory ... erstmal ohne Nutzen baubar, den Zweck entscheiden wir spaeter")
struct("A0WreckedBuilding17", "Wrecked Building (test)", F["WreckedBuilding17"]["model"], 2, 2, 1200, 90, 400, 3)
struct("A0OldFactory", "Old Factory (test)", F["OldFactory"]["model"], 2, 2, 1500, 100, 450, 2)
# --- Ruinen (Engine modruin, Wunsch 21:19 "jede zerstoerte Struktur hinterlaesst eine Ruine ... verbleiben ungefaehr 15 Minuten"): Merkmale
#     ModRuin_<B>x<T> je Grundflaeche, Modell = Vanilla-Fabrikruine (blfactrd, 152 x 105) gleichmaessig auf die Grundflaeche skaliert,
#     bei hoeher-als-breit um 90 Grad gedreht
def ruin_model(w, b):
    src = None
    for d in (os.path.join(OUT, "features"), os.path.join(BASE, "features")):
        for f in (os.listdir(d) if os.path.isdir(d) else []):
            if f.lower() == F["BarbTechRuin"]["model"].lower(): src = os.path.join(d, f)
        if src: break
    L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
    rot = b > w
    ww, bb = (b, w) if rot else (w, b)
    k = min(ww * 128 * 0.9 / 152.0, bb * 128 * 0.9 / 105.0)
    out, mode = [], 0
    for l in L:
        t = l.split()
        if t and t[0] in ("POINTS", "POLYGONS", "CONNECTORS", "LEVEL", "LEVELS"):
            mode = {"POINTS": 1, "CONNECTORS": 3}.get(t[0], 0); out.append(l); continue
        if mode in (1, 3) and len(t) == 3:
            x, y, z = (float(v) * k for v in t)
            if rot: x, z = -z, x
            out.append("\t%.2f %.2f %.2f" % (x, y, z)); continue
        out.append(l)
    name = "modruin_%dx%d.pie" % (w, b)
    open(os.path.join(OUT, "features", name), "w", encoding="latin-1", newline="").write("\n".join(out))
    return name
base_f = dict(F["BarbTechRuin"])
for w in (1, 2, 3):
    for b in (1, 2, 3):
        fr = dict(base_f)
        fr.update({"id": "ModRuin_%dx%d" % (w, b), "name": "Ruin", "model": ruin_model(w, b), "width": w, "breadth": b, "type": "BUILDING",
                   "damageable": 0, "hitpoints": 500, "armour": 10, "lineOfSight": 0, "tileDraw": 1})
        F[fr["id"]] = fr
json.dump(F, open(os.path.join(ST, "features.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

# --- Siedlungen
SETS = {"D": ("A0SettleDesert", "Settlement (desert)", ["Ruin1", "Ruin10", "Ruin3", "Ruin4", "Ruin5", "Ruin6", "Ruin7", "Ruin8", "Ruin9", "miruin2",
                                                     "WreckedBuilding17", "WaterBuilding3"], 1),
        "W": ("A0SettleWinter", "Settlement (winter)", ["LogCabin1", "LogCabin2", "LogCabin3", "LogCabin4", "LogCabin5"], 1),
        "C": ("A0SettleCity", "Settlement (city)", ["building1", "building10", "building11", "building12", "building2", "building3", "building7",
                                                  "building8", "WaterBuilding", "WaterBuilding2"], 2)}
nvar = 0
for key, (sid, name, feats, size) in SETS.items():
    first = None
    for fid in feats:
        if fid not in F:
            print("   Merkmal fehlt:", fid); continue
        f = F[fid]
        w, b = min(2, int(f.get("width", 1))), min(2, int(f.get("breadth", 1)))
        big = w * b > 1
        struct("A0SettleV-%s-%s" % (key, fid), "%s (%s)" % (name.split(" (")[0], fid), f["model"], w, b,
               1200 if big else 500, 90 if big else 30, 400 if big else 150, 3 if big else 1)
        first = first or f["model"]
        nvar += 1
    struct(sid, name, first, size, size, 500, 30, 150, 1)

json.dump(S, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

# --- schwarzer Rauch: Vanilla-Rauchmodell, Effektseite abgedunkelt (Alpha bleibt)
fx = open(os.path.join(BASE, "effects", "fxsmoke.pie"), encoding="latin-1").read().replace("\r", "")
open(os.path.join(OUT, "effects", "fxsmokeblk.pie"), "w", encoding="latin-1", newline="").write(fx.replace("page-18-fx.png", "page-1397-blacksmoke.png"))
src = os.path.join(OUT, "texpages", "page-18-fx.png")
if not os.path.exists(src): src = os.path.join(BASE, "texpages", "page-18-fx.png")
a = np.asarray(Image.open(src).convert("RGBA")).astype(np.float32)
a[..., :3] = a[..., :3] * 0.18 + 6          # fast schwarz, ein Hauch Grau in den hellen Stellen
Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "texpages", "page-1397-blacksmoke.png"))

# --- Freischalten
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "A0SettleDesert" not in js:
    add = ('\ttry { var f0 = 0; try { f0 = playerData[P].faction; } catch (e2) {} if (!f0) { enableStructure("A0BaBaHut", P); } } catch (e) {}   // Huette nur fuer Scavengers (22.11.)\n'
           '\ttry { enableStructure("A0OilTowerV", P); enableStructure("A0LabHeavyWeapons", P); enableStructure("A0LabIndirect", P); enableStructure("A0LabLaserOptics", P); enableStructure("A0WreckedBuilding17", P); enableStructure("A0OldFactory", P); } catch (e) {}   // Vanilla-Kartengebaeude zum Ansehen (22.11.)\n'
           '\ttry { makeComponentAvailable("WreckBall", P); makeComponentAvailable("B2crane2", P); makeComponentAvailable("tracked01-Scav", P); } catch (e) {}   // Abrissfahrzeug ab Spielbeginn (22.11. 21:19)\n'
           '\ttry { var ts = (typeof tilesetType !== "undefined") ? tilesetType : "ARIZONA"; enableStructure(ts === "URBAN" ? "A0SettleCity" : (ts === "ROCKIES" ? "A0SettleWinter" : "A0SettleDesert"), P); } catch (e) {}   // Siedlung des Kartensatzes (22.11.)\n')
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
    open(M, "w", encoding="utf-8").write(js)
print("Vanilla-Gebaeude baubar: Huette (Scav), Oelturm, 3 Labore, Wrecked Building, Old Factory, Abrissfahrzeug ab Start; Siedlungen Wueste/Winter/Stadt mit %d Haeusern; Ruinen ModRuin_1x1..3x3; schwarzer Rauch" % nvar)
