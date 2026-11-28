"""nukesilo.py OUT - (Wunsch 18.11. 00:56, "perfekt genau so") Atomraketen-Silo.
- Bauwerk A0NukeSilo (2x2, teuer, lange Bauzeit): Modell = WZ-Raketensilo blmssilo.pie (Nexus-Silo mit Strahlenwarnzeichen) x1.8.
- Das Silo baut die Rakete selbst: Nachladezeit = Bauzeit der Rakete (6 Minuten); beim Start kostet die Rakete 1500 Energie.
- Ziel waehlen wie beim Lasersatelliten: Silo anwaehlen, Ziel anklicken. Die Rakete (effects/modnukemissile.pie) steigt aus dem Silo,
  fliegt im Bogen zum Ziel, Atompilz, grosser Flaechenschaden (Engine modnuke).
- Waffen: NukeMissile (Unterklasse LAS_SAT, nur fuer Zielwahl/Nachladezeit) und NukeBlast (der eigentliche Einschlag).
- Forschung R-Sys-NukeSilo nach dem Atomkraftwerk."""
import sys, os, json, copy, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wz_scale import scale_pie

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
W_ = os.path.dirname(os.path.abspath(__file__))
src = None
for d in (os.path.join(OUT, "structs"), os.path.join(W_, "base", "structs"), "/tmp/claude-0/cmp/base/structs"):
    p = os.path.join(d, "blmssilo.pie")
    if os.path.exists(p):
        src = p
        break
if src is None:
    sys.exit("FEHLT blmssilo.pie")
txt = open(src, encoding="latin-1", newline="").read()
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "modnukesilo.pie"), "w", encoding="latin-1", newline="").write(scale_pie(txt, 1.8))

J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
S, Wp, R = J("structure"), J("weapons"), J("research")

w = copy.deepcopy(Wp["LasSat"])
w.update({"id": "NukeMissile", "name": "Nuclear Missile", "firePause": 3600, "damage": 1, "radius": 1, "radiusDamage": 0,
          "periodicalDamage": 0, "periodicalDamageRadius": 0, "periodicalDamageTime": 0, "longRange": 99999, "shortRange": 99999,
          "longHit": 100, "shortHit": 100})   # gleiche Reichweiten -> gleiche Trefferquote (sonst Fehlermeldung im Log)
for k in ("model", "mountModel", "flightGfx", "muzzleGfx"):
    w.pop(k, None)
Wp["NukeMissile"] = w
b = copy.deepcopy(Wp["LasSat"])
b.update({"id": "NukeBlast", "name": "Nuclear Blast", "weaponSubClass": "MISSILE", "movement": "DIRECT", "flightSpeed": 30000,
          "damage": 3200, "minimumDamage": 40, "radius": 896, "radiusDamage": 2400, "periodicalDamage": 220, "periodicalDamageRadius": 640,
          "periodicalDamageTime": 120, "firePause": 10, "longRange": 99999, "shortRange": 99999, "longHit": 100, "shortHit": 100,
          "explosionWav": "lsrexpl.ogg", "hitGfx": "FXMelt.PIE", "missGfx": "FXMelt.PIE", "waterGfx": "FXMelt.PIE", "effectSize": 400,
          "numExplosions": 6})
for k in ("model", "mountModel", "flightGfx", "muzzleGfx", "weaponWav"):
    b.pop(k, None)
Wp["NukeBlast"] = b

s = copy.deepcopy(S["A0LasSatCommand"])
s.update({"id": "A0NukeSilo", "name": "Nuclear Missile Silo", "structureModel": ["modnukesilo.pie"], "width": 2, "breadth": 2, "height": 1,
          "buildPower": 2500, "buildPoints": 7000, "hitpoints": 4500, "weapons": ["NukeMissile"]})
s.pop("baseModel", None)
S["A0NukeSilo"] = s

pre = [x for x in ("R-Struc-NuclearPlant", "R-Sys-RocketSilo", "R-Sys-Engineering01") if x in R][:1]
R["R-Sys-NukeSilo"] = {"iconID": "IMAGE_RES_WEAPONTECH", "id": "R-Sys-NukeSilo", "name": "Nuclear Missile Silo", "requiredResearch": pre,
                       "researchPoints": 9000, "researchPower": 900, "resultStructures": ["A0NukeSilo"], "statID": "A0NukeSilo"}
Wj("structure", S); Wj("weapons", Wp); Wj("research", R)

M = os.path.join(OUT, "script", "modsetup.js")
if os.path.exists(M):
    js = open(M, encoding="utf-8").read()
    if "R-Sys-NukeSilo" not in js:
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableResearch(\"R-Sys-NukeSilo\", P); } catch (e) {}   // Atomraketen-Silo (18.11.)\n", 1)
        open(M, "w", encoding="utf-8").write(js)
print("Atomraketen-Silo A0NukeSilo (2x2, modnukesilo.pie), Waffen NukeMissile/NukeBlast, Forschung R-Sys-NukeSilo nach %s" % pre)
