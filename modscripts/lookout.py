"""lookout.py OUT -> Scav-Aussichtsturm als einfacher Sensorturm (Wunsch 18.11. 15:22: "Dieses Turmmodell sehe ich nirgendwo bei den
Scavs ... dachte das war ein basic Sensorturm ... bitte wieder bei den Scavs ganz normal unterbringen").
Das Original (LookOutTower, Holzturm mit Huette, blbrlook.pie) steht nur auf Karten und ist als "Eckmauer" mit Mini-Sensor (2,5 Felder)
angelegt - nicht baubar. Neu: A0BaBaLookout = baubare Verteidigung mit eigenem Sensor wie der erste Sensorturm (8 Felder, Artillerie
kann darueber zielen), ab Spielbeginn im Scav-Baumenue."""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
SN = json.load(open(os.path.join(ST, "sensor.json"), encoding="utf-8"))
S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
R = json.load(open(os.path.join(ST, "research.json"), encoding="utf-8"))

base = dict(SN["SensorTower1Mk1"])
base.update({"id": "BaBaLookoutSensor", "name": "Scavenger Lookout", "location": "DEFAULT", "designable": 0})
for k in ("sensorModel", "mountModel"):
    base.pop(k, None)
SN["BaBaLookoutSensor"] = base

S["A0BaBaLookout"] = {
    "id": "A0BaBaLookout", "name": "Scavenger Lookout Tower", "type": "DEFENSE",
    "structureModel": ["blbrlook.PIE"], "sensorID": "BaBaLookoutSensor", "ecmID": "ZNULLECM",
    "width": 1, "breadth": 1, "height": 2,
    "buildPower": 60, "buildPoints": 200, "hitpoints": 300, "armour": 8, "thermal": 6, "resistance": 100, "strength": "MEDIUM",
}
res = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0BaBaLookout" not in res:
    res.append("A0BaBaLookout")

json.dump(SN, open(os.path.join(ST, "sensor.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
json.dump(S, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
json.dump(R, open(os.path.join(ST, "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Aussichtsturm: A0BaBaLookout (Sensor 8 Felder) im Scav-Baumenue")
