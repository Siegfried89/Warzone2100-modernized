"""nexusdeck.py OUT - (Wunsch 23.11. 00:16) "den Rumpf (ohne die Ketten) auch spielbar machen": Rumpf "ScavNexusDeck" = die Deckplatte des
Vanilla-Fahrgestells "scavenger nexus track" (nextrack.pie, Mehrspieler) ohne die beiden Ketten - frei kombinierbar mit allen Laufwerken
(Raeder/Ketten/Halbketten/Luftkissen in der Groesse des Vanilla-Rumpfs Dragon, der zur Platte L69 B25 passt, dazu Scavenger Wheels/Tracks), eine Waffe oben in der
Mitte. Werte wie der Vanilla-Rumpf ScavNEXUStrack; fuer alle ab Spielbeginn baubar. VOR scavpropimd.py.   nexusdeck.py OUT"""
import sys, os, json, copy
import numpy as np

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); CB = os.path.join(OUT, "components", "bodies")
SRC = "/tmp/claude-0/cmp/mp/components/bodies/nextrack.pie"
L = open(SRC, encoding="latin-1").read().replace("\r", "").split("\n")
page = next(l.split()[2] for l in L if l.startswith("TEXTURE"))
i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
P = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)])
j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
pol = [L[j + 1 + k].split() for k in range(m)]
# nur die Deckplatte: das zusammenhaengende Teil, das die Mitte (x = 0) ueberspannt; die Ketten sind eigene Teile
par = list(range(n))
def f(x):
    while par[x] != x: par[x] = par[par[x]]; x = par[x]
    return x
for p in pol:
    idx = [int(v) for v in p[2:2 + int(p[1])]]
    for a in idx[1:]: par[f(a)] = f(idx[0])
deck_roots = {f(v) for v in range(n) if P[v, 0] < -5} & {f(v) for v in range(n) if P[v, 0] > 5}
keep = [p for p in pol if f(int(p[2])) in deck_roots]
used = sorted({int(v) for p in keep for v in p[2:2 + int(p[1])]}); remap = {o: k for k, o in enumerate(used)}
Q = P[used].copy()
Q[:, 2] -= (Q[:, 2].max() + Q[:, 2].min()) / 2.0          # laengs mittig, damit die Laufwerke darunter passen
top = Q[:, 1].max()
o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(used)]
o += ["\t%.3f %.3f %.3f" % tuple(q) for q in Q]
o.append("POLYGONS %d" % len(keep))
for p in keep:
    c = int(p[1]); o.append("\t" + " ".join(p[:2] + [str(remap[int(v)]) for v in p[2:2 + c]] + p[2 + c:]))
o += ["CONNECTORS 1", "\t0 0 %d" % round(top)]
os.makedirs(CB, exist_ok=True)
open(os.path.join(CB, "nexusdeck.pie"), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")

B = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8"))
b = copy.deepcopy(B.get("ScavNEXUStrack", B["Body4ABT"]))
b.update({"id": "ScavNexusDeck", "name": "Nexus Deck", "model": "nexusdeck.pie", "designable": 1, "class": "Droids", "size": "LIGHT", "weaponSlots": 1,
          "propulsionExtraModels": copy.deepcopy(B["Body14SUP"]["propulsionExtraModels"])})   # Laufwerke im Format des Dragon (passt zur Platte L69 B25)
ext = Q.max(0) - Q.min(0)
b["headlight"] = [round(ext[0] / 2 * 0.7, 2), round(top * 0.8, 2), round(Q[:, 2].min(), 2)]
B["ScavNexusDeck"] = b
json.dump(B, open(os.path.join(ST, "body.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "ScavNexusDeck" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { makeComponentAvailable("ScavNexusDeck", P); } catch (e) {}   // Nexus-Deckplatte als Rumpf (23.11. 00:16)\n', 1)
    open(M, "w", encoding="utf-8").write(js)
print("Rumpf ScavNexusDeck: Deckplatte aus nextrack.pie (%d Punkte, L%.0f B%.0f), Laufwerke im Dragon-Format" % (len(used), ext[2], ext[0]))
