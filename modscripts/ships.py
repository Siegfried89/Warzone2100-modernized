"""ships.py OUT - Wunsch 12.11. 21:17 (P14) "blaue NTW-Ruempfe (Fisch/Delfin/Wal) als Schiffe", Material 17.11. 14:56 gefunden:
NRS-Mod (NRSp436.wz, Kopie in w/ntw_src) mit den NTW-Ruempfen sebod1/2/3-ntw (Fisch leicht, Delfin mittel, Wal schwer; blaue Bordwand,
grauer Aufbau, Textur page-14-droid-hubs-ntw.png 1024x1024).
 - Die drei Ruempfe als eigene Koerper (Modelle auf 0,55 wie alle Mod-Fahrzeuge ~0,5; Textur als eigene Seite page-475-ntwships.png),
   Waffen sitzen auf den Original-Anschluessen.
 - Antrieb "Naval" (Typ Propellor = faehrt nur auf Wasser; die Engine setzt neue Schiffe aufs naechste Wasserfeld bei der Fabrik und
   zeichnet sie mit wenig Tiefgang). Kein eigenes Antriebsmodell: der Rumpf ist das Schiff.
 - Sechs Schiffs-Vorlagen fuer die Fabrik (Ausnahme von "vorerst nur Combots", wie die MF-Panzer).
Laeuft NACH combotsonly.py (Freischaltung in modSetupPlayer).   ships.py OUT"""
import sys, os, json, copy, shutil, re

sys.path.insert(0, "/home/claude/w")
from wz_scale import scale_pie

OUT = sys.argv[1]
SRC = "/home/claude/w/ntw_src"
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages"); BD = os.path.join(OUT, "components", "bodies")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

PAGE = "page-475-ntwships.png"
shutil.copyfile(os.path.join(SRC, "page-14-droid-hubs-ntw.png"), os.path.join(TP, PAGE))
F = 0.55
HULLS = [   # (Koerper-ID, Name, Modell, WZ-Vorlage fuer die Werte, Groesse)
    ("NTWShipFish", "Fish", "sebod1-ntw.pie", "Body1REC", "LIGHT"),
    ("NTWShipDolphin", "Dolphin", "sebod2-ntw.pie", "Body5REC", "MEDIUM"),
    ("NTWShipWhale", "Whale", "sebod3-ntw.pie", "Body11ABT", "HEAVY"),
]
B = J("body"); P = J("propulsion"); Wp = J("weapons"); Tp = J("templates")
for bid, name, model, base, size in HULLS:
    txt = open(os.path.join(SRC, model), encoding="latin-1").read()
    txt = re.sub(r"page-14-droid-hubs-ntw\.png", PAGE, txt)
    out = "ntw_" + model.replace("-ntw", "")
    open(os.path.join(BD, out), "w", encoding="latin-1", newline="\n").write(scale_pie(txt, F))
    b = copy.deepcopy(B[base])
    b.update({"id": bid, "name": name, "model": out, "designable": 1, "size": size, "weaponSlots": 1})
    b.pop("propulsionExtraModels", None)
    b["hitpoints"] = int(b["hitpoints"] * 1.15)      # Schiffe etwas zaeher (kein Gelaende-Schutz auf dem Wasser)
    B[bid] = b

# Antrieb: Propellor (nur Wasser), Tempo wie Luftkissen etwas langsamer, kein Modell (der Rumpf ist das Schiff)
p = copy.deepcopy(P["hover01"])
p.update({"id": "Naval", "name": "Naval", "type": "Propellor", "designable": 1, "speed": int(P["hover01"]["speed"] * 0.85)})
p.pop("model", None)
for k in ("acceleration", "deceleration"):
    if k in p:
        p[k] = int(p[k] * 0.8)
P["Naval"] = p

SHIPS = [   # (Vorlage, Name, Rumpf, Waffe)
    ("NTW_FishMG", "Fish MG Boat", "NTWShipFish", "MG3Mk1"),
    ("NTW_FishRocket", "Fish Rocket Boat", "NTWShipFish", "Rocket-Pod"),
    ("NTW_DolphinCannon", "Dolphin Gunboat", "NTWShipDolphin", "Cannon1Mk1"),
    ("NTW_DolphinMortar", "Dolphin Mortar Boat", "NTWShipDolphin", "Mortar1Mk1"),
    ("NTW_WhaleCannon", "Whale Destroyer", "NTWShipWhale", "Cannon375mmMk1"),
    ("NTW_WhaleHowitzer", "Whale Artillery Ship", "NTWShipWhale", "Howitzer105Mk1"),
]
parts = {"Naval"}
made = []
for tid, name, body, wep in SHIPS:
    if wep not in Wp:
        print("Schiff %s: Waffe %s fehlt - uebersprungen" % (tid, wep)); continue
    Tp[tid] = {"available": True, "body": body, "id": tid, "name": name, "propulsion": "Naval", "type": "DROID", "weapons": [wep]}
    parts |= {body, wep}
    made.append(name)
W("body", B); W("propulsion", P); W("templates", Tp)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // NTW-Schiffe (17.11.)\n' % x for x in sorted(parts))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
assert add in js, "modSetupPlayer nicht gefunden"
open(M, "w", encoding="utf-8").write(js)
print("NTW-Schiffe: " + ", ".join(made))
