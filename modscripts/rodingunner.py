"""rodingunner.py OUT - (Wunsch 24.11. 15:19 "falsches Infanteriemodell fuer die Scav-MG-Stellungen"): der Schuetze auf der Plattform der
Scav-MG-Halterung (bbaaturret.pie - MG-Turm, MG-Nester, MG-Posten) war noch der alte Scav (bbaagunner.py backt ihn frueh ein, bevor die
Rodin-Modelle kommen). Jetzt: Plattform, Treppchen und Pfosten der Halterung bleiben (Ebene 1, page-420), der Schuetze ist der Rodin-Low-Poly-
Scav in Ziel-Haltung mit Pfosten unter dem MG wie auf den Scav-Autos (Ebene 2 aus scavcar_gunner.pie, eigene Texturseite); das MG sitzt auf
seinem Anschluss (Haende am Griff). PIE 4 (Textur je Ebene). NACH scavcars.py.   rodingunner.py OUT"""
import sys, os

OUT = sys.argv[1]
W = os.path.join(OUT, "components", "weapons")
T = os.path.join(W, "bbaaturret.pie")
G = os.path.join(W, "scavcar_gunner.pie")


def parse(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    tex = next(l.split()[2] for l in L if l.startswith("TEXTURE"))
    pi = next(k for k, l in enumerate(L) if l.startswith("POINTS"))
    n = int(L[pi].split()[1]); pts = [L[pi + 1 + q].split()[:3] for q in range(n)]
    qi = next(k for k, l in enumerate(L) if l.startswith("POLYGONS"))
    m = int(L[qi].split()[1]); pol = [L[qi + 1 + q].split() for q in range(m)]
    conn = None
    for k, l in enumerate(L):
        if l.startswith("CONNECTORS"): conn = L[k + 1].split()
    return L[0].split()[1], tex, pts, pol, conn


ver, ttex, tpts, tpol, tconn = parse(T)
if ver == "4":
    print("rodingunner: bbaaturret.pie ist schon umgebaut"); sys.exit(0)
gver, gtex, gpts, gpol, gconn = parse(G)

# Ebene 1: Halterung ohne den alten Schuetzen (dessen Flaechen liegen in der rechten Atlas-Haelfte, u >= 0.5)
keep = []
for p in tpol:
    c = int(p[1]); us = [float(p[2 + c + 2 * k]) for k in range(c)]
    if min(us) >= 0.5: continue
    keep.append(p)
used = sorted({int(v) for p in keep for v in p[2:2 + int(p[1])]})
remap = {o: i for i, o in enumerate(used)}
pts1 = [tpts[o] for o in used]
pol1 = [p[:2] + [str(remap[int(v)]) for v in p[2:2 + int(p[1])]] + p[2 + int(p[1]):] for p in keep]

out = ["PIE 4", "TYPE 200", "TEXTURE 0 %s 0 0" % ttex, "LEVELS 2",
       "LEVEL 1", "TYPE 200", "TEXTURE 0 %s 0 0" % ttex, "POINTS %d" % len(pts1)]
out += ["\t" + " ".join(p) for p in pts1]
out += ["POLYGONS %d" % len(pol1)] + ["\t" + " ".join(p) for p in pol1]
out += ["CONNECTORS 1", "\t" + " ".join(gconn)]                 # MG an den Haenden des Rodin-Schuetzen
out += ["LEVEL 2", "TYPE 200", "TEXTURE 0 %s 0 0" % gtex, "POINTS %d" % len(gpts)]
out += ["\t" + " ".join(p) for p in gpts]
out += ["POLYGONS %d" % len(gpol)] + ["\t" + " ".join(p) for p in gpol]
out.append("")
open(T, "w", encoding="latin-1", newline="").write("\n".join(out))
print("Scav-MG-Halterung: alter Schuetze raus (%d Flaechen), Rodin-Schuetze rein (%d Flaechen), MG-Anschluss %s statt %s" %
      (len(tpol) - len(keep), len(gpol), " ".join(gconn), " ".join(tconn)))
