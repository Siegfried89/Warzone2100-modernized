"""concretestart.py OUT - (Wunsch 29.11. 00:29)
"Beide Bunker - Beton und normal scavenger bunker sollen am anfang baubar sein. nicht NUR als upgrade.
 Alle betonvarianten auch. Also immer als upgrade UND eigens baubar. Beton von anfang an erforschbar machen."
 - Betonbunker (A0BaBaBunkerConcrete) ab Start im Baumenue (Start-Forschung R-Sys-Spade1Mk1); weiterhin Ausbau des Scav-Bunkers.
   Die Bunker in den Stellungen setzt pitbunker.py ab Start.
 - Beton-Varianten der Scav-Bauwerke sind Ausbau UND eigenes Bauwerk (Engine modupgrade/validLocation seit 29.11.: auf das eigene,
   fertige Grundbauwerk gesetzt ersetzt der Ausbau es, auf freiem Boden wird er gewoehnlich gebaut):
     Betonbunker -> Scav-Bunker, Munitionsdepot (Beton) -> Munitionsdepot, Beton-Panzersperre -> Igel,
     Hardcrete-Mauer und Mayday-Betonmauer -> Scav-Mauer, Hardcrete-Tor -> Scav-Tor
 - Beton-Forschung ab Start erforschbar: "Hardcrete" (R-Defense-HardcreteWall) und "Concrete Bunker" nur noch nach der Start-Forschung.
NACH pitbunker.py, mdwall.py, mdprops.py, mdbuild.py.   concretestart.py OUT"""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")


def load(n, default=None):
    p = os.path.join(ST, n + ".json")
    if not os.path.exists(p):
        return default
    return json.load(open(p, encoding="utf-8"))


def save(n, d, sort=True):
    json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=sort)


S, R = load("structure"), load("research")
U = load("structupgrades", {})

# 1. ab Start baubar
start = R.get("R-Sys-Spade1Mk1")
added = []
if isinstance(start, dict):
    lst = start.setdefault("resultStructures", [])
    for sid in ("A0BaBaBunker", "A0BaBaBunkerConcrete", "A0BaBaBunkerPitHex", "A0BaBaBunkerPitSquare"):
        if sid in S and sid not in lst:
            lst.append(sid); added.append(sid)

# 2. Beton-Varianten: Ausbau UND eigenes Bauwerk (Ausbau -> Grundbauwerk)
PAIRS = (("A0BaBaBunkerConcrete", "A0BaBaBunker"),
         ("A0BaBaAmmoDepotCon", "A0BaBaAmmoDepot"),
         ("A0TankTrapHeavy", "A0BaBaHedgehog"),
         ("A0HardcreteMk1Wall", "A0BaBaHorizontalWall"),
         ("A0MaydayWall", "A0BaBaHorizontalWall"),
         ("A0HardcreteMk1Gate", "A0BaBaGate"))
ups = []
for new, base in PAIRS:
    if new not in S or base not in S:
        continue
    a, b = S[new], S[base]
    if (a.get("width", 1), a.get("breadth", 1)) != (b.get("width", 1), b.get("breadth", 1)):
        print("concretestart: Groesse passt nicht, kein Ausbau:", new, base)
        continue
    U[new] = base
    ups.append(new)

# 3. Beton ab Start erforschbar
# (die Engine zeigt Forschung ohne Voraussetzung nur, wenn ein Skript sie freigibt - darum als Voraussetzung die Start-Forschung
#  R-Sys-Spade1Mk1, die jeder Spieler zu Beginn hat)
freed = []
for rid in ("R-Defense-HardcreteWall", "R-Defense-BunkerConcrete"):
    r = R.get(rid)
    if isinstance(r, dict) and r.get("requiredResearch") != ["R-Sys-Spade1Mk1"]:
        r["requiredResearch"] = ["R-Sys-Spade1Mk1"]
        freed.append(rid)

save("structure", S); save("research", R); save("structupgrades", U, sort=False)
print("Beton ab Start: baubar %s; Ausbau+eigen %s; Forschung frei %s" % (", ".join(added) or "-", ", ".join(ups) or "-", ", ".join(freed) or "-"))
