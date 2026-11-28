"""scavnohover.py OUT - Wunsch 17.11. 13:02: "Alle Hovervarianten und Laservarianten der Scav-Fraktionsfahrzeuge weg."
Entfernt jede Scav-Vorlage (ID, Rumpf oder Antrieb mit '-Scav'), die auf Luftkissen faehrt oder eine Laserwaffe traegt (auch
Laser-Cyborgs der Scavs). (24.11. 02:13: die Scav-Luftkissen-Antriebe hover0X-Scav sind wieder im Designer waehlbar.)
Die normalen Fraktionen behalten ihre Luftkissen- und Laservorlagen. NACH scavprune.py."""
import json, os, sys
OUT = sys.argv[1]; ST = os.path.join(OUT, "stats")
def J(n): return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def S(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
T, P = J("templates"), J("propulsion")
drop = []
for k, v in T.items():
    if not isinstance(v, dict): continue
    body, prop, ws = v.get("body", ""), v.get("propulsion", ""), v.get("weapons", [])
    if not (k.endswith("-Scav") or body.endswith("-Scav") or prop.endswith("-Scav")): continue
    hover = "hover" in prop.lower() or str(P.get(prop, {}).get("type", "")).lower() == "hover"
    laser = any("laser" in w.lower() for w in ws)
    if hover or laser: drop.append(k)
for k in drop: T.pop(k)
nd = 0
# (Wunsch 24.11. 02:13 "natuerlich ALLE Antriebe einbauen"): die Scav-Luftkissen-Antriebe bleiben im Designer waehlbar (nach Forschung);
# entfernt werden nur die Luftkissen-/Laser-VORLAGEN der Scav-Fraktion (Wunsch 17.11.)
for k, v in P.items():
    if k.endswith("-Scav") and "hover" in k.lower() and isinstance(v, dict):
        v["designable"] = 1
S("templates", T); S("propulsion", P)
print("Scav-Fraktion: %d Luftkissen-/Laser-Vorlagen entfernt (Luftkissen-Antriebe bleiben waehlbar)" % len(drop))
