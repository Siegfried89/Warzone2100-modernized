"""bridges.py OUT - (Wunsch 22.11. 18:27 "Bruecken"; 20:26 "ja perfekt" zum Vanilla-Aussehen): Strassen- und Eisenbahnbruecken ueber Wasser
(Engine modbridge).
 - Bauwerke A0Bridge (Strassenbruecke) und A0RailTrackBridge (Eisenbahnbruecke; zaehlt als Gleis): 1 Feld, passierbar, auf Wasser und Land
   baubar, ziehbar wie Mauern, ab Spielbeginn. Die Gleis-Zeichenhilfe setzt ueber Wasser von selbst Eisenbahnbruecken.
 - Aussehen ganz aus Vanilla (keine eigenen Modelle mehr): die Engine zeichnet ueber Wasser die Brueckenmitte mit Pfeiler (features/mibridge.pie),
   am Ufer das Brueckenende (features/mibridg1.pie); auf der Eisenbahnbruecke liegt das Gleis auf der Fahrbahn. Im Baumenue zeigt das Bauwerk
   die Vanilla-Brueckenmitte.
 - Merkmal A0BridgeWreck: das Vanilla-Brueckenwrack (mibrdfuk.pie) auf einem Feld - bleibt zurueck, wenn eine Bruecke zerstoert wird (Engine).
   Zerstoerbar (Truemmer wegschiessen und neu bauen).
Laeuft NACH trains.py (gleiches Freischalten in modsetup.js) und NACH modsetup.py.   bridges.py OUT"""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")

sp = os.path.join(ST, "structure.json"); S = json.load(open(sp, encoding="utf-8"))
base = dict(S["A0RailTrack"])
for sid, name, power in (("A0Bridge", "Bridge", 40), ("A0RailTrackBridge", "Rail Bridge", 55)):
    b = dict(base)
    b.update({"id": sid, "name": name, "structureModel": ["mibridge.pie"], "passable": True, "hitpoints": 900, "armour": 25,
              "thermal": 25, "strength": "HARD", "buildPower": power, "buildPoints": 120})
    S[sid] = b
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

fp = os.path.join(ST, "features.json"); F = json.load(open(fp, encoding="utf-8"))
w = dict(F.get("WreckedBridge", {}))
w.update({"id": "A0BridgeWreck", "name": "Bridge Wreck", "model": "mibrdfuk.pie", "width": 1, "breadth": 1, "type": "BUILDING",
          "damageable": 1, "hitpoints": 400, "armour": 10, "tileDraw": 1, "lineOfSight": 0})
F["A0BridgeWreck"] = w
json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "A0RailTrackBridge" not in js:
    add = "".join('\ttry { enableStructure("%s", P); } catch (e) {}   // Bruecken (22.11.)\n' % x for x in ("A0Bridge", "A0RailTrackBridge"))
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
    open(M, "w", encoding="utf-8").write(js)
print("Bruecken: A0Bridge, A0RailTrackBridge mit Vanilla-Modellen (mibridge/mibridg1), Wrack A0BridgeWreck (mibrdfuk)")
