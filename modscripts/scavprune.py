"""scavprune.py OUT  -- Entscheidung des Nutzers vom 13.11. 03:16 zu den Scav-Lkw (A bis E):
  A  Scav-Pickup        = STANDARD-Lkw (Kapazitaet 2 Faesser; bestimmt die Standard-Kapazitaet)
  D  Scav-Radlader      = in der Hinterhand: Daten bleiben, aber nicht baubar und nicht im Designer (spaeter freischaltbar: available=true)
  B  Pritschen-Lkw, C Traktor, E Tank-Lkw (Variante B)  = ganz weg (Vorlagen, Rumpf, Aufbau, Forschung, Modelldateien)
Der Oeltransporter 'ScavTanker' (Original-Tankmesh, aufrecht) bleibt: der Oelkreislauf braucht ihn (Raffinerie -> Kraftwerk).
(24.11.) Der Pickup 'ScavLkw' faehrt nur noch Wracks (Bergung): Oel faehrt nur der Oeltanker, Munitionskisten der Schuetzenpanzer."""
import json, os, sys
OUT = sys.argv[1]; ST = os.path.join(OUT, "stats")
def J(n): return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def S(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
T, B, C, R = J("templates"), J("body"), J("construction"), J("research")
DROP_T = ("ScavPickup", "ScavTraktor", "ScavTankerB")
# (Wunsch 24.11. 17:01 "Fasstransporter-Trucks GANZ entfernen") / (17:46 "Wrack-Bergung - ok, bring den Truck wieder zurueck fuer diese Aufgabe"):
# der Pickup ist wieder baubar, faehrt aber nur noch Wracks (modrecover) - kein Oel (nur Oeltanker), keine Munitionskisten (Schuetzenpanzer)
T["ScavLkw"] = {"available": True, "body": "Body15TRK-Scav", "construct": "ScavBed1", "id": "ScavLkw", "name": "Scav-Pickup", "propulsion": "wheeled01-Scav", "type": "CONSTRUCT"}
DROP_B = ("Body16TRK-Scav", "Body17TRK-Scav")
DROP_C = ("ScavBed2", "ScavBed3", "ScavTankB")
for k in DROP_T: T.pop(k, None)
T["ScavRadlader"]["available"] = False
B["Body18TRK-Scav"]["designable"] = 0
C["ScavBucket"]["designable"] = 0
for k in DROP_B: B.pop(k, None)
for k in DROP_C: C.pop(k, None)
rc = R["R-Sys-Spade1Mk1"].get("resultComponents", [])
R["R-Sys-Spade1Mk1"]["resultComponents"] = [k for k in rc if k not in DROP_B + DROP_C]
for k, t in T.items():
    if isinstance(t, dict) and (t.get("body") in DROP_B or t.get("construct") in DROP_C):
        raise SystemExit("Vorlage %s verweist noch auf entfernte Teile: %s / %s" % (k, t.get("body"), t.get("construct")))
for n, d in (("templates", T), ("body", B), ("construction", C), ("research", R)): S(n, d)
rem = 0
for rel in ("components/bodies/scavlkw.pie", "components/bodies/scavtrak.pie", "components/weapons/scavbed2.pie", "components/weapons/scavbed3.pie", "components/weapons/scavtank.pie"):
    p = os.path.join(OUT, rel)
    if os.path.exists(p): os.remove(p); rem += 1
print("Scav-Lkw bereinigt: Pickup nur fuer Wrack-Bergung, Radlader in Reserve (nicht baubar), B/C/E-Tank entfernt, %d Modelldateien gelöscht" % rem)
