"""destroyer.py OUT - Wunsch 17.11. 18:41/19:36/20:08: "Ich moechte genau dieses Schiffsmodell (4.6.0-beta2-Vorschaubild) und kein eigens
gebautes." Gefunden 19:48: Test-Mod "morefort.zip" aus warzone2100 PR #4421 (Kopie: w/morefort_src, beim Nutzer in der Mod-Sammlung).
 - Rumpf "Body101" (Destroyer, Aufbau drhbod101.pie) + Schiffsrumpf prhnaval3.pie (als Antriebsmodell fuer "Naval", wie in morefort),
   3 Waffenplaetze auf den Original-Anschluessen; Modelle wie alle Mod-Fahrzeuge auf 0,5.
 - Waffe "RocketSuperQuarter" (Quarter Heavy Rocket) mit Original-Modellen gnwpfrkt2/trwpfrkt2 und Muendungsfeuer fxmrocat2;
   Reichweiten/Fluggeschwindigkeit wie alle Mod-Waffen halbiert.
 - Vorlage "Destroyer" (Body101 + Naval + 3 x Quarter Heavy Rocket) wie im PR, fuer alle Spieler baubar (modsetup.js).
 - Ersetzt die nachgebaute Fregatte (frigate.py laeuft nicht mehr).
Laeuft NACH ships.py (Antrieb Naval).   destroyer.py OUT"""
import sys, os, json, shutil, copy

sys.path.insert(0, "/home/claude/w")
from wz_scale import scale_pie

OUT = sys.argv[1]
SRC = "/home/claude/w/morefort_src"
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
F = 0.5

def put(rel, scale=True):
    txt = open(os.path.join(SRC, rel), encoding="latin-1").read()
    dst = os.path.join(OUT, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, "w", encoding="latin-1", newline="\n").write(scale_pie(txt, F) if scale else txt)

for rel in ("components/bodies/drhbod101.pie", "components/prop/prhnaval3.pie",
            "components/weapons/gnwpfrkt2.pie", "components/weapons/trwpfrkt2.pie"):
    put(rel)
put("effects/fxmrocat2.pie", scale=False)

MB, MW = (json.load(open(os.path.join(SRC, "stats", n + ".json"), encoding="utf-8")) for n in ("body", "weapons"))
B, Wp, P, T = J("body"), J("weapons"), J("propulsion"), J("templates")
assert "Naval" in P, "ships.py muss vorher laufen (Antrieb Naval)"

b = copy.deepcopy(MB["Body101"])
b["propulsionExtraModels"] = {"Naval": {"left": "prhnaval3.pie"}}
B["Body101"] = b

w = copy.deepcopy(MW["RocketSuperQuarter"])
for k in ("shortRange", "longRange", "minRange", "flightSpeed"):
    if k in w and w[k]:
        w[k] = max(1, int(round(w[k] * 0.5)))
w["model"] = "gnwpfrkt2.pie"; w["mountModel"] = "trwpfrkt2.pie"; w["muzzleGfx"] = "fxmrocat2.pie"
Wp["RocketSuperQuarter"] = w

T["Destroyer"] = {"available": True, "body": "Body101", "id": "Destroyer", "name": "Destroyer", "propulsion": "Naval",
                  "type": "DROID", "weapons": ["RocketSuperQuarter", "RocketSuperQuarter", "RocketSuperQuarter"]}
for k in [k for k, v in T.items() if v.get("body") == "ModFrigateBody"]:
    del T[k]                                                    # nachgebaute Fregatte raus
W("body", B); W("weapons", Wp); W("templates", T)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Destroyer aus morefort (17.11.)\n' % x
              for x in ("Body101", "RocketSuperQuarter", "Naval"))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Destroyer (morefort): Rumpf Body101 + Schiffsrumpf prhnaval3.pie, Waffe Quarter Heavy Rocket, Vorlage Destroyer (3 Raketen)")
