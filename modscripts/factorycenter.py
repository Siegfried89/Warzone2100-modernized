"""factorycenter.py OUT - (Wunsch 24.11. 16:42 "Die Factory ist nicht tile-zentriert ... erstmal zentrieren und dann schauen"):
das Scav-Fabrikmodell (blbrbfac: Halle mit Schornstein, Vanilla-Kampagne) liegt um ~15 Einheiten nach +x versetzt in seiner 2x1-Grundflaeche
(x -96..125). Fabrik (A0LightFactory, alle Ausbaustufen und Module), Cyborg-Fabrik und Scav-Fabrik: Modell auf die Feldmitte schieben
(Mitte des Umrisses in x und z = 0), Anschlusspunkte mit. Groesse unveraendert. Laeuft spaet (nach glanzbau.py), idempotent.
factorycenter.py OUT"""
import sys, os
OUT = sys.argv[1]
SD = os.path.join(OUT, "structs")
NAMES = ["blbrbfac.pie", "sc_blbrbfac_blcfact1.pie", "sc_blbrbfac_blfact0.pie", "sc_blbrbfac_blfact1.pie", "sc_blbrbfac_blfact2.pie",
         "sc_blbrbfac_factory_module1.pie", "sc_blbrbfac_factory_module2.pie"]
files = {f.lower(): f for f in os.listdir(SD)}
done = []
for nm in NAMES:
    f = files.get(nm.lower())
    if f is None: continue
    p = os.path.join(SD, f)
    L = open(p, encoding="latin-1").read().replace("\r", "").split("\n")
    pts = []
    for i, l in enumerate(L):
        if l.startswith("POINTS"):
            n = int(l.split()[1]); pts += [(i + 1 + j) for j in range(n)]
    xs = [float(L[k].split()[0]) for k in pts]; zs = [float(L[k].split()[2]) for k in pts]
    cx = (min(xs) + max(xs)) / 2.0; cz = (min(zs) + max(zs)) / 2.0
    if abs(cx) < 0.6 and abs(cz) < 0.6: continue
    def fmt(v): return ("%.3f" % v).rstrip("0").rstrip(".")
    for k in pts:
        w = L[k].split()
        w[0] = fmt(float(w[0]) - cx); w[2] = fmt(float(w[2]) - cz)
        L[k] = "\t" + " ".join(w)
    for i, l in enumerate(L):
        if l.startswith("CONNECTORS"):
            for j in range(int(l.split()[1])):
                w = L[i + 1 + j].split()   # x, Tiefe, Hoehe
                w[0] = fmt(float(w[0]) - cx); w[1] = fmt(float(w[1]) - cz)
                L[i + 1 + j] = "\t" + " ".join(w)
    open(p, "w", encoding="latin-1", newline="").write("\n".join(L))
    done.append("%s (%.1f / %.1f)" % (f, -cx, -cz))
print("Fabrik-Modelle zentriert:", ", ".join(done) if done else "schon zentriert")
