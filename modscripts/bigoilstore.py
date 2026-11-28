"""bigoilstore.py OUT - (Wunsch 22.11. 18:27 "grosses Oellager", vorgemerkt seit 20.11. "schwarze Lagerhallen"; 20:26: Vanilla-Modell statt
Eigenbau, und "Mach alle dieser drei Gebaeude erstmal baubar, ich muss das ingame ansehen. Ich wuerde gerne alle drei so benutzen, dass jedes
einen Zweck hat."):
 - A0BaBaOilStoreBig = grosses Oellager mit dem Vanilla-Modell BarbWarehouse2 (dunkle Wellblechhalle, features/blware2.pie), 2x1 Felder.
   Fasst 48 Faesser (Engine modoil: storeCapOf) - sonst wie der Oellagerturm (Lkw/Tanker liefern an, das naechste Kraftwerk wird versorgt).
 - A0BaBaWarehouse1 (BarbWarehouse1, blware1.pie, 2x1) und A0BaBaWarehouse3 (BarbWarehouse3, blware3.pie, 1x1): vorerst ohne Aufgabe baubar
   zum Ansehen im Spiel - der Zweck kommt, wenn der Nutzer ihn festlegt.
Alle drei ab Spielbeginn baubar. Laeuft NACH refinery.py und modsetup.py.   bigoilstore.py OUT"""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
sp = os.path.join(ST, "structure.json"); S = json.load(open(sp, encoding="utf-8"))
b = dict(S["A0BaBaOilStore"])
b.update({"id": "A0BaBaOilStoreBig", "name": "Large Oil Depot", "structureModel": ["blware2.pie"], "width": 2, "breadth": 1,
          "hitpoints": 1400, "armour": 18, "thermal": 14, "buildPower": 220, "buildPoints": 450, "strength": "MEDIUM", "height": 2})
b.pop("baseModel", None)
S["A0BaBaOilStoreBig"] = b
for sid, name, mdl, wd in (("A0BaBaWarehouse1", "Warehouse 1 (test)", "blware1.pie", 2), ("A0BaBaWarehouse3", "Warehouse 3 (test)", "blware3.pie", 1)):
    w = dict(S["A0BaBaOilStore"])
    w.update({"id": sid, "name": name, "structureModel": [mdl], "width": wd, "breadth": 1, "type": "GENERIC", "hitpoints": 900, "armour": 12,
              "thermal": 10, "buildPower": 80, "buildPoints": 200, "strength": "MEDIUM", "height": 2})
    w.pop("baseModel", None)
    S[sid] = w
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = ""
for sid in ("A0BaBaOilStoreBig", "A0BaBaWarehouse1", "A0BaBaWarehouse3"):
    if ('"%s"' % sid) not in js:
        add += '\ttry { enableStructure("%s", P); } catch (e) {}   // Vanilla-Lagerhallen (22.11.)\n' % sid
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Lagerhallen (Vanilla): grosses Oellager A0BaBaOilStoreBig = blware2 (2x1, 48 Faesser), A0BaBaWarehouse1 = blware1, A0BaBaWarehouse3 = blware3")
