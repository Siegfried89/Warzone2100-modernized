"""MG-Nester (Scav): die beiden leeren Sandsack-Gruben (quadratisch / sechseckig) mit dem MG-Schuetzen auf seiner kleinen Metallplattform.
  A0BaBaMGNestSquare / A0BaBaMGNestHex   Waffe "BabaTowerMG" (wie der MG-Turm), Infanterie darf hinein (bekommt Deckung)
Der Schuetze steht innen auf dem Grubenboden (Anschluss 4 hoch), seine Brust und das MG ragen ueber die Sandsaecke (Wand 28 hoch).
nest.py OUT"""
import sys, os, json, re
OUT = sys.argv[1]
S = os.path.join(OUT, "structs")
for src, dst in (("pitsq.pie", "nestsq.pie"), ("pithx.pie", "nesthx.pie")):
    t = open(os.path.join(S, src), encoding="latin-1", newline="").read()
    t2 = re.sub(r"(CONNECTORS 1\s+)\S+\s+\S+\s+\S+", r"\g<1>0 0 4", t)
    assert t2 != t, "Anschluss nicht gefunden"
    open(os.path.join(S, dst), "w", encoding="latin-1", newline="").write(t2)
sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
tower = st["A0BaBaGunTower"]; pit = st["A0BaBaPitSquare"]; ids = []
for (sid, nm, mdl) in (("A0BaBaMGNestSquare", "MG Nest", "nestsq.pie"), ("A0BaBaMGNestHex", "MG Nest (hex)", "nesthx.pie")):
    e = dict(pit)
    e.update({"id": sid, "name": nm, "structureModel": [mdl], "hitpoints": 240, "armour": 10, "thermal": 8, "buildPower": 60, "buildPoints": 30,
              "strength": "MEDIUM", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 1, "infantryPassable": True,
              "weapons": list(tower["weapons"]), "sensorID": tower.get("sensorID", "DefaultSensor1Mk1")})
    st[sid] = e; ids.append(sid)
json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
for i in ids:
    if i not in res: res.append(i)
json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("MG-Nester:", ", ".join(ids))
