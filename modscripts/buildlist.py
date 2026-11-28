"""buildlist.py OUT - Wunsch 16.11. 19:54: Baumenue aufraeumen. Gebaeude lassen sich jetzt beim Platzieren durch Ziehen drehen
(Maustaste halten, in die gewuenschte Richtung ziehen, loslassen) - die gedrehten Kopien der Stellungen (Moerser-/Raketen-/
Panzerabwehr-Stellung 90/180/270) braucht es nicht mehr im Baumenue. Die Daten bleiben (Karten/Spielstaende), nur die Freischaltung faellt weg."""
import sys, os, json, re
OUT = sys.argv[1]; ST = os.path.join(OUT, "stats")
R = json.load(open(os.path.join(ST, "research.json"), encoding="utf-8"))
S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
pat = re.compile(r"^A0BaBa(MortarPit|RocketPit|RocketPitAT)R(90|180|270)$")
n = 0
for k, v in R.items():
    rs = v.get("resultStructures")
    if not rs: continue
    keep = [s for s in rs if not pat.match(s)]
    if len(keep) != len(rs):
        n += len(rs) - len(keep); v["resultStructures"] = keep
for base, nm in (("A0BaBaMortarPit", "Mortar Pit"), ("A0BaBaRocketPit", "Rocket Pit"), ("A0BaBaRocketPitAT", "AT Rocket Pit")):
    if base in S: S[base]["name"] = nm   # " 0" am Namen weg
json.dump(R, open(os.path.join(ST, "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
json.dump(S, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Baumenue: %d gedrehte Stellungs-Kopien aus der Freischaltung genommen" % n)
