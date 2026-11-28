"""scavrate.py OUT - Wunsch 17.11. 12:56: "Warum schiessen meine leichte Geschuetz Scav-Busse mit Schnellfeuer? Die Munition ist ruckzuck
weg. Warum ist dort nicht der normale WZ-Feuermodus?"
Ursache: Die Scav-Busse (Vorlage BabaBusCan, auch das Feuerwehrauto BabaFireCan) tragen die Kampagnen-Waffe 'BabaBusCannon' mit
Feuerpause 1 s (Kampagnenwerte). Im normalen Gefecht feuert die Bus-Kanone ('BusCannon') und die leichte Kanone alle 3 s.
Hier bekommt die Kampagnen-Bus-Kanone denselben Takt wie im Gefecht (Feuerpause 30 = 3 s; Artillerie-Fassung im selben Verhaeltnis)."""
import json, os, sys
OUT = sys.argv[1]; ST = os.path.join(OUT, "stats")
p = os.path.join(ST, "weapons.json")
W = json.load(open(p, encoding="utf-8"))
ref = W.get("BusCannon", {}).get("firePause", 30)
done = []
for k in ("BabaBusCannon", "BabaBusCannon_ARTY"):
    if k in W:
        old = W[k].get("firePause", 10)
        W[k]["firePause"] = int(round(ref * (1.8 if k.endswith("_ARTY") else 1.0)))
        done.append("%s %s->%s" % (k, old, W[k]["firePause"]))
json.dump(W, open(p, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Scav-Bus-Kanone im WZ-Takt: " + ", ".join(done))
