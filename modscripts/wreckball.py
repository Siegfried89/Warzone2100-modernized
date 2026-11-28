"""wreckball.py OUT -> Abriss-Fahrzeug (Wunsch 17): Konstruktionsteil WreckBall (Bagger-Fuehrerhaus mit Gitterausleger, Kette und Abrissbirne statt Schaufel)
+ Schablone WreckerTruck (Bagger-Fahrgestell B2crane2, Ketten). Das Teil baut kaum (constructPoints 6), reisst aber 4x so schnell ab (Engine: droidUpdateDemolishing);
beim Abreissen/Bauen schwingt die Birne (Engine: component.cpp, nur Anzeige)."""
import sys, os, json, copy, re

OUT = sys.argv[1]
# (Wunsch 18.11. 12:22) "Das hier meinte ich mit der Abrissglocke. Das Modell nehmen. Falls du ein eigenes gebaut hast, loesch das.
# Diese Abrissglocke als eigenen Systemturm hinzufuegen ... eine Schwing-Animation hinzufuegen."
# -> Original-WZ-Modell des Abriss-Symbols (structs/icdozer.pie: Kran mit Kette und Birne). Geteilt in
#    components/weapons/modwreckcrane.pie (Kran = Systemturm, Anschluss 0 = Aufhaengepunkt der Kette) und
#    components/weapons/modwreckpend.pie (Kette + Birne, Ursprung im Aufhaengepunkt) - die Engine laesst die Birne pendeln (modbuild::ballSwing).
#    Das fruehere eigene Modell (scavwreckball.pie) entfaellt.
SRC = None
for d in (os.path.join(OUT, "structs"), "/tmp/claude-0/cmp/base/structs"):
    for f in (os.listdir(d) if os.path.isdir(d) else []):
        if f.lower() == "icdozer.pie": SRC = os.path.join(d, f)
    if SRC: break
L = open(SRC, encoding="latin-1").read().replace("\r", "").split("\n")
hdr = [l for l in L[:6] if l.startswith(("TYPE", "TEXTURE"))]
i = next(k for k, l in enumerate(L) if l.startswith("POINTS"))
n = int(L[i].split()[1]); pts = [[float(v) for v in L[i + 1 + k].split()[:3]] for k in range(n)]
j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS"))
m = int(L[j].split()[1]); pols = [L[j + 1 + k].split() for k in range(m)]
PEND = set(range(0, 8)) | set(range(14, 28))       # Kette (0-7) und Birne (14-27)
SC = 0.45                                         # Teilgroesse wie die uebrigen Mod-Systemtuerme
ZC = 32.0                                         # Drehkranz-Mitte (Fahrwerk des Krans liegt bei z 11..53) -> Ursprung
PIV = (0.0, 106.0, -28.0)                         # Aufhaengepunkt der Kette (Auslegerspitze)
def tr(p, piv=None):
    x, y, z = p
    if piv is None: return (x * SC, y * SC, (z - ZC) * SC)
    return ((x - piv[0]) * SC, (y - piv[1]) * SC, (z - piv[2]) * SC)
def write(path, keep, piv, conn):
    used = sorted({int(v) for q in pols if set(int(x) for x in q[2:2 + int(q[1])]) <= keep for v in q[2:2 + int(q[1])]})
    mp = {o: k for k, o in enumerate(used)}
    out = ["PIE 2"] + hdr + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(used)]
    out += ["\t%.2f %.2f %.2f" % tr(pts[o], piv) for o in used]
    pl = []
    for q in pols:
        c = int(q[1]); idx = [int(x) for x in q[2:2 + c]]
        if not set(idx) <= keep: continue
        pl.append("\t%s %d %s %s" % (q[0], c, " ".join(str(mp[x]) for x in idx), " ".join(q[2 + c:])))
    out += ["POLYGONS %d" % len(pl)] + pl
    if conn is not None:
        out += ["CONNECTORS 1", "\t%d %d %d" % conn]
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    return len(used), len(pl)
WD = os.path.join(OUT, "components", "weapons"); os.makedirs(WD, exist_ok=True)
pv = tr(PIV)
# Anschluss in der Datei: x, Tiefe, Hoehe (ganze Zahlen)
a = write(os.path.join(WD, "modwreckcrane.pie"), set(range(n)) - PEND, None, (round(pv[0]), round(pv[2]), round(pv[1])))
b = write(os.path.join(WD, "modwreckpend.pie"), PEND, PIV, None)
for old in ("scavwreckball.pie",):
    op = os.path.join(WD, old)
    if os.path.exists(op): os.remove(op)
print("Abrissbirne: Original-Modell icdozer.pie -> Kran %d Punkte/%d Flaechen, Pendel %d/%d" % (a + b))

sp = os.path.join(OUT, "stats", "construction.json"); C = json.load(open(sp, encoding="utf-8"))
w = copy.deepcopy(C["scavCrane2"])
w.update({"id": "WreckBall", "name": "Wrecking Ball", "sensorModel": "modwreckcrane.pie", "hitpoints": 60, "weight": 1500, "designable": 1,
          "constructPoints": 6, "buildPower": 40})
C["WreckBall"] = w
json.dump(C, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
tp = os.path.join(OUT, "stats", "templates.json"); T = json.load(open(tp, encoding="utf-8"))
T["WreckerTruck"] = {"available": True, "body": "B2crane2", "construct": "WreckBall", "id": "WreckerTruck", "name": "Wrecker", "propulsion": "tracked01-Scav", "type": "CONSTRUCT"}
json.dump(T, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); R = json.load(open(rp, encoding="utf-8"))
rc = R["R-Sys-Spade1Mk1"].setdefault("resultComponents", [])
if "WreckBall" not in rc: rc.append("WreckBall")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
# (26.11. 22:35) die fruehere Freischaltung hier (enableComponent = nur erforschbar) ist geloescht - freigeschaltet wird das
# Abrissfahrzeug ab Spielbeginn in vanillabuild.py (makeComponentAvailable WreckBall + Rumpf + Ketten)
