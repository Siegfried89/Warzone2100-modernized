"""scavtracks.py OUT - (Wunsch 22.11. 23:41) "Scavenger Nexus Track (Nr. 29) ist schon eine Scav-Propulsion, richtig? Falls nicht - machen."
In Vanilla ist "ScavNEXUStrack" (nextrack.pie) ein RUMPF (Kettenfahrgestell mit Deckplatte, Ultimate Scavengers), kein Laufwerk.
Neues Laufwerk "Scavenger Tracks" (trackedNX-Scav): die beiden Ketten von nextrack.pie (ohne Deckplatte), je Rumpf auf den Platz der
Vanilla-Kette dieses Rumpfes gebracht (Spur, Breite, Hoehe und Laenge wie prltrk1/prmtrk1/prhtrk1/prstrk1 usw.) - wie alle Vanilla-
Laufwerke passt es sich so an jeden Rumpf an. Werte wie die Pluenderer-Ketten (tracked01-Scav, Tempo/Gewicht der normalen Ketten);
ab Spielbeginn baubar. NACH scavspeed.py.   scavtracks.py OUT"""
import sys, os, json, re
import numpy as np

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); CP = os.path.join(OUT, "components", "prop")
os.makedirs(CP, exist_ok=True)
PID = "trackedNX-Scav"
SRC = "/tmp/claude-0/cmp/mp/components/bodies/nextrack.pie"
DIRS = [os.path.join(OUT, "components", "prop"), "/tmp/claude-0/cmp/mp/components/prop", "/tmp/claude-0/cmp/base/components/prop"]


def find(name):
    for d in DIRS:
        if os.path.isdir(d):
            for f in os.listdir(d):
                if f.lower() == name.lower(): return os.path.join(d, f)
    return None


def load(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    page = next(l.split()[2] for l in L if l.startswith("TEXTURE"))
    i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
    P = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)])
    j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
    pol = [L[j + 1 + k].split() for k in range(m)]
    return P, pol, page


# Ketten aus nextrack.pie (rechts: x > 0, links: x < 0; die Deckplatte in der Mitte faellt weg)
NP_, NPOL, NPAGE = load(SRC)
def side_part(sign):
    keep = [p for p in NPOL if all(np.sign(NP_[int(v), 0]) == sign and abs(NP_[int(v), 0]) > 12.6 for v in p[2:2 + int(p[1])])]
    used = sorted({int(v) for p in keep for v in p[2:2 + int(p[1])]})
    return used, keep
R_USED, R_POL = side_part(1.0); L_USED, L_POL = side_part(-1.0)


def place(used, pol, x_in, x_out, h, z0, z1, sign, pts_out, pol_out):
    Q = NP_[used]
    lo, hi = Q.min(0), Q.max(0)
    remap = {}
    for o in used:
        p = NP_[o]
        ax = abs(p[0]); t = (ax - abs(lo[0] if sign > 0 else hi[0])) / max(1e-6, (hi[0] - lo[0]))
        x = sign * (x_in + t * (x_out - x_in))
        y = (p[1] - lo[1]) / max(1e-6, hi[1] - lo[1]) * h
        z = z0 + (p[2] - lo[2]) / max(1e-6, hi[2] - lo[2]) * (z1 - z0)
        remap[o] = len(pts_out); pts_out.append((x, y, z))
    for p in pol:
        c = int(p[1]); pol_out.append(p[:2] + [str(remap[int(v)]) for v in p[2:2 + c]] + p[2 + c:])


B = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8"))
P = json.load(open(os.path.join(ST, "propulsion.json"), encoding="utf-8"))
src = P.get("tracked01-Scav") or P["tracked01"]
p = json.loads(json.dumps(src)); p.update({"id": PID, "name": "Scavenger Tracks", "designable": 1, "type": "Tracked"})
for fld in ("speed", "weight"):
    if fld in P.get("tracked01", {}): p[fld] = P["tracked01"][fld]
p.pop("model", None)
P[PID] = p

n = 0
for bid, bd in B.items():
    ex = bd.get("propulsionExtraModels")
    if not isinstance(ex, dict) or "tracked01" not in ex: continue
    ref = find(ex["tracked01"].get("left", ""))
    if ref is None: continue
    RP = load(ref)[0]
    right = RP[RP[:, 0] > 0]
    if len(right) < 4: continue
    x_in, x_out = right[:, 0].min(), right[:, 0].max()
    h = right[:, 1].max() - max(0.0, right[:, 1].min()); z0, z1 = right[:, 2].min(), right[:, 2].max()
    pts, pol = [], []
    place(R_USED, R_POL, x_in, x_out, h, z0, z1, 1.0, pts, pol)
    place(L_USED, L_POL, x_in, x_out, h, z0, z1, -1.0, pts, pol)
    name = "mst_%s.pie" % re.sub(r"[^a-z0-9]+", "", bid.lower())
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % NPAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    o += ["\t%.3f %.3f %.3f" % q for q in pts] + ["POLYGONS %d" % len(pol)] + ["\t" + " ".join(q) for q in pol]
    open(os.path.join(CP, name), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
    ex[PID] = {"left": name}
    n += 1
json.dump(B, open(os.path.join(ST, "body.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
p["model"] = "mst_body5rec.pie" if os.path.exists(os.path.join(CP, "mst_body5rec.pie")) else next((f for f in os.listdir(CP) if f.startswith("mst_")), "prltrk1.pie")
json.dump(P, open(os.path.join(ST, "propulsion.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if PID not in js:
    js = js.replace('\ttry { makeComponentAvailable("tracked01-Scav", P); } catch (e) {}\n',
                    '\ttry { makeComponentAvailable("tracked01-Scav", P); } catch (e) {}\n\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Scavenger Tracks (22.11. 23:41)\n' % PID, 1)
    open(M, "w", encoding="utf-8").write(js)
print("Scavenger Tracks (%s): Ketten aus nextrack.pie an %d Ruempfen (Platz der Vanilla-Kette)" % (PID, n))
