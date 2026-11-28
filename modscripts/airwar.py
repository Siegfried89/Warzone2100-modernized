"""airwar.py OUT - Luftkampf (Antwort 18.11. 17:52 auf die Frage zum Transporter-Flug: "so dass die Dogfights von Flugeinheiten gegenseitig
moeglich sind"): jede Bordwaffe der Flieger (VTOL-Waffen, Hubschrauber-Waffen), die direkt schiesst, darf auch Luftziele erfassen ("ShootAir").
Bomben, EMP-Bomben, der Bunker-Buster und Steilfeuer-Sonderwaffen bleiben reine Bodenwaffen. Die Engine (src/modairwar.cpp) laesst Flieger dann im Vorbeiflug auf
feindliche Flieger feuern und untaetige Flieger Luftkaempfe aufnehmen. Laeuft nach allen Skripten, die Waffen anlegen."""
import sys, os, json

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "weapons.json")
W = json.load(open(sp, encoding="utf-8"))
tp = os.path.join(OUT, "stats", "templates.json")
T = json.load(open(tp, encoding="utf-8"))
pp = os.path.join(OUT, "stats", "propulsion.json")
P = json.load(open(pp, encoding="utf-8"))

air_props = {k for k, p in P.items() if p.get("type") == "Lift" or p.get("alwaysFlying")}
flier_weapons = {w for t in T.values() if t.get("propulsion") in air_props for w in t.get("weapons", [])}
flier_weapons |= {k for k in W if "VTOL" in k.upper()}

NO_AIR_SUB = {"BOMB", "EMP"}
NO_AIR_ID = {"Rocket-VTOL-BB"}          # Bunker-Buster: nur gegen Bunker

def flags_of(w):
    f = w.get("flags")
    if f is None:
        return []
    return list(f) if isinstance(f, list) else [f]

added = []
for k in sorted(flier_weapons):
    w = W.get(k)
    if w is None or k in NO_AIR_ID or w.get("weaponSubClass") in NO_AIR_SUB:
        continue
    if w.get("movement") not in ("DIRECT", "HOMING-DIRECT"):
        continue                         # Steilfeuer / Ebenen-Sonderwaffen (Orbitalbombe, Tektonik-Torpedo) bleiben wie sie sind
    fl = flags_of(w)
    if "ShootAir" in fl or "AirOnly" in fl:
        continue
    fl.append("ShootAir")
    w["flags"] = fl[0] if len(fl) == 1 else fl
    added.append(k)

json.dump(W, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Luftkampf: %d Flieger-Waffen, neu auch gegen Luftziele: %s" % (len(flier_weapons), ", ".join(added) or "-"))
