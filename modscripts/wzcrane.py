"""Kran mit dem ORIGINAL-WZ-Modell (features/micrane.pie), zerlegt fuer die Animation (Wunsch 16.11. Punkt 4):
  structs/scavcrane.pie            Mast (steht still)      - ersetzt den selbstgebauten Gittermast aus crane.py
  components/weapons/scavcranejib.pie   Ausleger + Fuehrerhaus + Gegengewicht (dreht sich: Sensor-Mechanik bzw. Baustellen-Kran der Engine)
  components/weapons/scavcranemount.pie Drehkranz (winzig)
Drehpunkt = Mastmitte. Texturen (je Tileset) wie im Original. wzcrane.py OUT   (NACH crane.py)"""
import sys, os

OUT = sys.argv[1]
SRC = "/tmp/claude-0/cmp/base/features/micrane.pie"
PIVOT_X, PIVOT_Z = 6.5, 0.0
JOINT_Y = 95.0    # Hoehe des Drehkranzes (oberer Mastteil dreht mit)

L = open(SRC, encoding="latin-1").read().replace("\r", "").split("\n")
head = []
i = 0
while not L[i].startswith("POINTS"):
    if not L[i].startswith("LEVELS") and not L[i].startswith("LEVEL "):
        head.append(L[i])
    i += 1
n = int(L[i].split()[1])
pts = [tuple(map(float, L[i + 1 + k].split()[:3])) for k in range(n)]
i += 1 + n
assert L[i].startswith("POLYGONS")
m = int(L[i].split()[1])
polys = []
for k in range(m):
    t = L[i + 1 + k].split()
    cnt = int(t[1])
    idx = list(map(int, t[2:2 + cnt]))
    rest = t[2 + cnt:]
    polys.append((t[0], idx, rest))


def is_mast(idx):
    return all(pts[j][1] <= JOINT_Y + 0.5 for j in idx)


def write(path, sel, shift, connector=None):
    used = sorted({j for p in sel for j in p[1]})
    remap = {j: k for k, j in enumerate(used)}
    o = list(head) + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(used)]
    for j in used:
        x, y, z = pts[j]
        o.append("\t%.3f %.3f %.3f" % (x - shift[0], y - shift[1], z - shift[2]))
    o.append("POLYGONS %d" % len(sel))
    for fl, idx, rest in sel:
        o.append("\t%s %d %s %s" % (fl, len(idx), " ".join(str(remap[j]) for j in idx), " ".join(rest)))
    if connector is not None:
        o += ["CONNECTORS 1", "\t%d %d %d" % connector]
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
    return len(used), len(sel)


mast = [p for p in polys if is_mast(p[1])]
jib = [p for p in polys if not is_mast(p[1])]
a = write(os.path.join(OUT, "structs", "scavcrane.pie"), mast, (PIVOT_X, 0.0, PIVOT_Z), (0, 0, int(JOINT_Y)))   # PIE-Connector: x, y, HOEHE (16.11.: vorher Hoehe als y -> Ausleger stand 95 daneben am Boden)
b = write(os.path.join(OUT, "components", "weapons", "scavcranejib.pie"), jib, (PIVOT_X, JOINT_Y, PIVOT_Z))
# Drehkranz: ein winziges Dreieck im Mast (Engine braucht ein Modell)
o = list(head) + ["LEVELS 1", "LEVEL 1", "POINTS 3", "\t-1 0 -1", "\t1 0 -1", "\t0 0 1", "POLYGONS 1", "\t200 3 0 1 2 0.70 0.80 0.71 0.80 0.70 0.81"]
open(os.path.join(OUT, "components", "weapons", "scavcranemount.pie"), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
print("WZ-Kran zerlegt: Mast", a, "Ausleger", b)
