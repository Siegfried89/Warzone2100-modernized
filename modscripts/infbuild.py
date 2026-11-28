"""infbuild.py OUT -> Infanterie kann bauen (Wunsch 25): alle Kampf-Infanterie-Vorlagen bekommen einen Spaten (Teil InfantrySpade: kein Gewicht,
keine Kosten, langsam), erscheinen in der Bauleiste und duerfen NUR Bauwerke mit "infantryBuildable" bauen (Graeben, Gruben, Sandsack-Mauern,
MG-Nester, Munitionskisten). Echte Pioniere (Cyb-ComEng) und Lkw bauen weiter alles."""
import json, os, sys, copy, re
OUT = sys.argv[1]
S = os.path.join(OUT, "stats")
def load(n): return json.load(open(os.path.join(S, n), encoding="utf-8"))
def save(n, d): json.dump(d, open(os.path.join(S, n), "w", encoding="utf-8"), indent="\t", sort_keys=True)

C = load("construction.json")
sp = copy.deepcopy(C["CyborgSpade"])
sp.update({"id": "InfantrySpade", "name": "Entrenching Tool", "buildPower": 0, "buildPoints": 0, "weight": 0, "hitpoints": 0,
           "constructPoints": 4, "designable": 0})
C["InfantrySpade"] = sp
save("construction.json", C)

P = load("propulsion.json")
legs = {k for k, v in P.items() if v.get("type") == "Legged" and not k.startswith("MFL_")}
T = load("templates.json")
n = 0
for k, t in T.items():
    if t.get("propulsion") in legs and t.get("type") in ("CYBORG", "CYBORG_SUPER", "PERSON") and t.get("weapons") and not t.get("construct"):
        t["construct"] = "InfantrySpade"
        n += 1
save("templates.json", T)

St = load("structure.json")
m = 0
for k, v in St.items():
    if re.match(r"^A0BaBa(Trench|Pit|SandbagWall|MGNest|AmmoBox)", k) and "AmmoBoxDrop" not in k:   # Kistenhaufen entstehen nur durch Abladen
        v["infantryBuildable"] = True
        m += 1
save("structure.json", St)

for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f): continue
    t = open(f, encoding="utf-8").read()
    if "InfantrySpade" in t: continue
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + "\n\t\ttry { makeComponentAvailable(\"InfantrySpade\", playnum); } catch (e) {}", 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t: t = t.replace(a, a + "\n\ttry { makeComponentAvailable(\"InfantrySpade\", selectedPlayer); } catch (e) {}", 1)
    open(f, "w", encoding="utf-8").write(t)
print("Infanterie-Spaten: %d Vorlagen, %d Bauwerke fuer Infanterie freigegeben" % (n, m))
