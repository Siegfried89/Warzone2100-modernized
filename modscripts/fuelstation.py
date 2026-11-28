"""fuelstation.py OUT - (Wunsch 20.11. 17:46) "Tankstellen sind auch Scav Reparaturzentren... ABER sie koennen nur bis 50% heilen. Fuer die
100% muessen sie zur Reparaturstation."
 - Engine (modfuel): nur Scav-Reparaturzentren (ScavRepairCentre) sind Tankstellen und heilen bis 50 %; die Reparaturstation
   (A0RepairCentre3) heilt bis 100 % und ist keine Tankstelle mehr.
 - Hier: das Scav-Reparaturzentrum ab Spielstart baubar (wie Raffinerie/Oellager: Forschung R-Sys-Spade1Mk1 + enableStructure beim
   Spielstart) und im Baumenue als "Fuel Station (Scav Repair)" benannt."""
import sys, os, json

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "structure.json")
S = json.load(open(sp, encoding="utf-8"))
if "ScavRepairCentre" in S:
    S["ScavRepairCentre"]["name"] = "Fuel Station (Scav Repair)"
    json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json")
R = json.load(open(rp, encoding="utf-8"))
rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "ScavRepairCentre" not in rs:
    rs.append("ScavRepairCentre")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f):
        continue
    t = open(f, encoding="utf-8").read()
    if "enableStructure(\"ScavRepairCentre\"" in t:
        continue
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + "\n\t\ttry { enableStructure(\"ScavRepairCentre\", playnum); } catch (e) {}", 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t:
            t = t.replace(a, a + "\n\ttry { enableStructure(\"ScavRepairCentre\", selectedPlayer); } catch (e) {}", 1)
    open(f, "w", encoding="utf-8").write(t)
print("Tankstelle: ScavRepairCentre ab Spielstart baubar (Fuel Station (Scav Repair))")
