"""scavinf.py OUT - Wunsch 17.11. 16:43: "Die Infanteriemodelle der Scavengers sind zu viele in der Liste. Alle Modelle alternieren - bei der
Fabrik, aber auch mit Cheat setzen. Es gibt nur 2 Varianten: MG und Panzerabwehr (Bunker Buster)."
 - Zwei Ruempfe mit ALLEN Modellen als abwechselnde Darstellung (alternativeModels; die Engine waehlt je Einheiten-Nummer, also auch fuer
   per Cheat/Skript gesetzte Einheiten): "Scavenger" (MG: Sprite-Scavs, Punks, Wildmane, Sunpunks, Dreadhawks, Marauder, Spikeguard ...)
   und "Scavenger RPG" (alle Bunkerbrecher-Modelle).
 - Zwei Fabrik-Vorlagen BaBaScav (MG) und BaBaScavRPG (Bunkerbrecher); alle bisherigen Scav-Infanterie-Vorlagen sind nicht mehr in der
   Bauliste (sie bleiben fuer Skripte/KI erhalten). Die Modell-Leiter (variantGroup) gilt fuer die neuen Ruempfe nicht.
Laeuft NACH allen Skripten, die Scav-Infanterie anlegen (variants, more, scavyel*, heavymg), VOR combotsonly.py.   scavinf.py OUT"""
import sys, os, json, copy

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); BD = os.path.join(OUT, "components", "bodies")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
Bd, Tp = J("body"), J("templates")

SCAV_T = [k for k, t in Tp.items() if isinstance(t, dict) and t.get("type") == "PERSON" and k.startswith("BaBa") and k != "BaBaCivilian"
          and t.get("weapons")]
mg, bb = [], []
for k in SCAV_T:
    t = Tp[k]; b = Bd.get(t.get("body"), {})
    ms = [b.get("model")] + list(b.get("alternativeModels", []) or [])
    for m in ms:
        if not m or not os.path.exists(os.path.join(BD, m)): continue
        (bb if "BabaBB" in t["weapons"] else mg).append(m)
uniq = lambda xs: list(dict.fromkeys(xs))
mg, bb = uniq(mg), uniq(bb)
assert mg and bb, "keine Scav-Modelle gefunden"
# 3D-Punk zuerst (Standardmodell), dann der Rest
mg.sort(key=lambda m: (m != "exbloke3d.pie", m))
bb.sort(key=lambda m: (m != "exbloke3dyb.pie", m))

def body(bid, src, models, name):
    v = copy.deepcopy(Bd[src])
    for k in ("variantGroup", "variantRank", "variantWeight", "variantRoll"): v.pop(k, None)
    v.update({"id": bid, "model": models[0], "alternativeModels": models[1:], "name": name})
    Bd[bid] = v

body("B1BaBaScav01", "B1BaBaPunk01", mg, "Scavenger")
body("B1BaBaScavRPG01", "B1BaBaSunB01" if "B1BaBaSunB01" in Bd else "B1BaBaPunk01", bb, "Scavenger RPG")
base_mg = copy.deepcopy(Tp["BaBaPunk"]); base_bb = copy.deepcopy(Tp.get("BaBaSunB", Tp["BaBaPunk"]))
for k in SCAV_T:
    Tp[k]["available"] = False
base_mg.update({"id": "BaBaScav", "name": "Scavenger", "body": "B1BaBaScav01", "weapons": ["BabaMG"], "available": True})
base_bb.update({"id": "BaBaScavRPG", "name": "Scavenger RPG", "body": "B1BaBaScavRPG01", "weapons": ["BabaBB"], "available": True})
Tp["BaBaScav"] = base_mg; Tp["BaBaScavRPG"] = base_bb
W("body", Bd); W("templates", Tp)
print("Scav-Infanterie: 2 Vorlagen - MG mit %d Modellen, Bunkerbrecher mit %d Modellen (abwechselnd); %d alte Vorlagen aus der Bauliste"
      % (len(mg), len(bb), len(SCAV_T)))
