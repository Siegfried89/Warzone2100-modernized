"""heavymg.py OUT - Wunsch 14.11. Punkt 4 (Teil): schweres MG fuer die Scav-Infanterie.
Die bisherige Schuss-Animation aus der Huefte gehoert kuenftig zum schweren MG. Neue Waffe "BabaHeavyMG": mehr Schaden, verteilt
seinen Schaden im Umkreis von 1 Feld (Streubeschuss), Ton = schweres MG aus Mayday (brrrrr). Fabrik-Eintrag "Scavenger Heavy MG"
(wuerfelt das Modell wie der normale Scavenger, modvariant). Laeuft NACH modsetup.py (traegt die Freischaltung in modsetup.js ein)."""
import sys, os, json, copy
OUT = sys.argv[1]
wp = os.path.join(OUT, "stats", "weapons.json"); W = json.load(open(wp, encoding="utf-8"))
tp = os.path.join(OUT, "stats", "templates.json"); T = json.load(open(tp, encoding="utf-8"))
b = W["BabaMG"]
h = copy.deepcopy(b)
h.update({"id": "BabaHeavyMG", "name": "Heavy MG",
          "damage": int(round(b.get("damage", 10) * 1.6)),
          "radius": 128,                                         # 1 Feld Streubeschuss
          "radiusDamage": int(round(b.get("damage", 10) * 1.6 * 0.6)),
          "firePause": max(3, int(b.get("firePause", 5)) - 1),
          "longHit": max(30, int(b.get("longHit", 60)) - 10),     # streut mehr
          "weaponWav": "mayday_mg_heli.ogg",
          "recoilValue": 40})
W["BabaHeavyMG"] = h
t = copy.deepcopy(T["BaBaPeople"])
t.update({"id": "BaBaHeavyMG", "name": "Scavenger Heavy MG", "weapons": ["BabaHeavyMG"], "available": True})
T["BaBaHeavyMG"] = t
json.dump(W, open(wp, "w", encoding="utf-8"), indent=4, sort_keys=True, ensure_ascii=False)
json.dump(T, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
mp = os.path.join(OUT, "script", "modsetup.js"); m = open(mp, encoding="utf-8").read()
line = '\ttry { makeComponentAvailable("BabaHeavyMG", P); } catch (e) {}\n'
if line not in m:
    k = m.index("function modSetupPlayer(P)\n{\n") + len("function modSetupPlayer(P)\n{\n")
    m = m[:k] + line + m[k:]
    open(mp, "w", encoding="utf-8").write(m)
print("schweres MG: Waffe BabaHeavyMG + Vorlage BaBaHeavyMG")
