"""barracks.py OUT - (Wunsch 20.11. 19:06) "Aus den Cryo Farmen von MF Baracken machen, die statt der Fabrik die Infanterietypen ausbilden.
Standardmaessig schon baubar."
 - A0CryoFarm und die MF-Kryo-Farmen (MFS_X1/Y1/Z1) werden Kasernen: Typ CYBORG FACTORY mit "barracks": true (Engine: bildet Personen und
   Cyborgs aus; fuer Spieler mit Oel-Wirtschaft bilden Fabriken keine Infanterie mehr aus). Modell bleibt die MF-Kryo-Farm.
 - Braucht Strom wie alle Produktionsgebaeude; ab Spielstart baubar (R-Sys-Spade1Mk1 + enableStructure beim Spielstart)."""
import sys, os, json

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "structure.json")
S = json.load(open(sp, encoding="utf-8"))
n = 0
for k, v in S.items():
    if not isinstance(v, dict):
        continue
    if k == "A0CryoFarm" or (k.startswith("MFS_") and v.get("name", "").startswith("Cryo Farm")):
        v.update({"type": "CYBORG FACTORY", "barracks": True, "productionPoints": 10, "moduleProductionPoints": 10, "requiresPower": True,
                  "sensorID": "DefaultSensor1Mk1"})
        v["name"] = "Barracks" if k == "A0CryoFarm" else "Barracks " + v.get("name", "").rsplit(" ", 1)[-1]
        n += 1
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json")
R = json.load(open(rp, encoding="utf-8"))
rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0CryoFarm" not in rs:
    rs.append("A0CryoFarm")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f):
        continue
    t = open(f, encoding="utf-8").read()
    if "enableStructure(\"A0CryoFarm\"" in t:
        continue
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + "\n\t\ttry { enableStructure(\"A0CryoFarm\", playnum); } catch (e) {}", 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t:
            t = t.replace(a, a + "\n\ttry { enableStructure(\"A0CryoFarm\", selectedPlayer); } catch (e) {}", 1)
    open(f, "w", encoding="utf-8").write(t)
print("Kasernen (ehem. Kryo-Farmen): %d, ab Spielstart baubar" % n)
