"""trucksfree.py OUT - (Wunsch 18.11. 02:44) "Nochmal pruefen, ob beide (Lkw und Oeltanker) auch ausbildbar sind ohne Voraussetzungen":
alle Teile der Scav-Lkw (Pickup, Pritschen-Lkw, Traktor, Radlader) und des Oeltankers werden fuer jeden Spieler sofort freigegeben
(modsetup.js modSetupPlayer), unabhaengig von Forschung und Mission; die Vorlagen sind "available"."""
import os, sys, json, re
OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
B, C, P, T = J("body"), J("construction"), J("propulsion"), J("templates")
parts = []
for tid, t in T.items():
    if t.get("construct") in C and str(t.get("construct", "")).startswith("Scav") or str(t.get("body", "")).endswith("TRK-Scav"):
        for k in ("body", "propulsion", "construct"):
            v = t.get(k)
            if v and v not in parts and (v in B or v in P or v in C):
                parts.append(v)
        t["available"] = True
for extra in ("Spade1Mk1", "ScavBed1", "ScavBed2", "ScavBed3", "ScavBucket", "ScavTank", "ScavTankB", "wheeled01-Scav", "tracked01-Scav"):
    if (extra in C or extra in P) and extra not in parts:
        parts.append(extra)
json.dump(T, open(os.path.join(ST, "templates.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join("\ttry { makeComponentAvailable(\"%s\", P); } catch (e) {}   // Lkw/Tanker ohne Voraussetzung (18.11.)\n" % p for p in parts if ('"%s"' % p) not in js)
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Lkw/Tanker ohne Voraussetzung: %s" % ", ".join(parts))
