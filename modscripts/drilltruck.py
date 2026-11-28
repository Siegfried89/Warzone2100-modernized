"""drilltruck.py OUT - Bohrfahrzeug (MF: CDrillTruck): Konstruktionsteil DrillRig + Schablone DrillTruck.
Das Bohren selbst (Fels im Untergrund aufbohren) macht die Engine (modlayerdig.cpp); sie erkennt das Fahrzeug am Teil "DrillRig".
Von Spielbeginn an verfuegbar und ausbildbar (wie der Schacht)."""
import sys, os, json, copy
OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "construction.json"); C = json.load(open(sp, encoding="utf-8"))
d = copy.deepcopy(C["Spade1Mk1"]); d.update({"id": "DrillRig", "name": "Drill Rig", "hitpoints": 140, "weight": 900, "designable": 1, "constructPoints": 6})
C["DrillRig"] = d
json.dump(C, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
tp = os.path.join(OUT, "stats", "templates.json"); T = json.load(open(tp, encoding="utf-8"))
T["DrillTruck"] = {"available": True, "body": "Body5REC", "construct": "DrillRig", "id": "DrillTruck", "name": "Drill Truck", "propulsion": "HalfTrack", "type": "CONSTRUCT"}
# (Wunsch 22.11. 01:11 "Bohrer von Anfang an ausbildbar"): zweite Vorlage aus Teilen, die ab Spielbeginn da sind (Radlader-Rumpf auf
# Scav-Ketten, wie der Bagger aus der Scav-Fabrik); die Cobra-Halbketten-Fassung kommt mit der Forschung dazu
T["DrillTruckScav"] = {"available": True, "body": "Body18TRK-Scav", "construct": "DrillRig", "id": "DrillTruckScav", "name": "Drill Rig", "propulsion": "tracked01-Scav", "type": "CONSTRUCT"}
json.dump(T, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); R = json.load(open(rp, encoding="utf-8"))
rc = R["R-Sys-Spade1Mk1"].setdefault("resultComponents", [])
if "DrillRig" not in rc: rc.append("DrillRig")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f): continue
    t = open(f, encoding="utf-8").read()
    if "DrillRig" in t: continue
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + "\n\t\ttry { makeComponentAvailable(\"DrillRig\", playnum); } catch (e) {}", 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t: t = t.replace(a, a + "\n\ttry { makeComponentAvailable(\"DrillRig\", selectedPlayer); } catch (e) {}", 1)
    open(f, "w", encoding="utf-8").write(t)
print("Bohrfahrzeug: Teil DrillRig + Schablone DrillTruck angelegt")
