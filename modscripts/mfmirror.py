"""mfmirror.py OUT - (Wunsch 20.11. 21:43 "Sie gehen rueckwaerts ... NICHTS stimmt"): Metal Fatigue rechnet "linkshaendig"
(x rechts, -y vorn, z hoch), Warzone rechtshaendig (x rechts, -z vorn, y hoch). Die Combot-Teile wurden bisher nur GEDREHT uebernommen
(MF -y -> Modell +z): der Combot schaute nach hinten und war seitenverkehrt. Richtig ist die Spiegelung (MF -y -> Modell -z).
Hier am Ende der Kette: alle Combot-Teile (components/bodies/mfp_*.pie) und ihre Leucht-Anbauten (Laserklinge, Energieschilde)
an z spiegeln - Punkte und Normalen z -> -z, Dreiecke mit umgekehrter Umlaufrichtung (samt UV und Normalen je Ecke) -, und die
Anbau-/Augenpunkte in mfmodular/parts.json ebenso. Die Engine (modcombot) setzt das Skelett mit derselben Abbildung zusammen.
Laeuft NACH mfsmooth.py (als letzter Schritt, der mfp_*.pie veraendert).   mfmirror.py OUT"""
import sys, os, glob, json

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies")
EF = os.path.join(OUT, "effects")
MD = os.path.join(OUT, "mfmodular")


def mirror(fn):
    L = open(fn, encoding="latin-1").read().split("\n")
    out = []
    i = 0
    mode = None
    n = 0
    while i < len(L):
        l = L[i]
        t = l.split()
        if t and t[0] in ("POINTS", "NORMALS", "POLYGONS", "CONNECTORS"):
            mode = t[0]; n = int(t[1]); out.append(l); i += 1
            for k in range(n):
                q = L[i + k].split()
                if mode in ("POINTS",):
                    x, y, z = float(q[0]), float(q[1]), float(q[2])
                    out.append("\t%s %s %s" % (q[0], q[1], ("%.4f" % (-z)).rstrip("0").rstrip(".") if z != 0 else "0"))
                elif mode == "CONNECTORS":
                    # PIE-Verbindungspunkte stehen als (x, z, y): z ist hier die zweite Zahl
                    out.append("\t%s %s %s" % (q[0], ("%.4f" % (-float(q[1]))).rstrip("0").rstrip("."), q[2]))
                elif mode == "NORMALS":
                    v = [float(x) for x in q]
                    c = [v[j:j + 3] for j in range(0, len(v), 3)]
                    c = [[a, b, -cz] for a, b, cz in c]
                    if len(c) == 3: c = [c[0], c[2], c[1]]
                    out.append("\t" + " ".join("%.4f" % x for c3 in c for x in c3))
                else:
                    flags, cnt = q[0], int(q[1])
                    idx = q[2:2 + cnt]; uv = q[2 + cnt:2 + 3 * cnt]; rest = q[2 + 3 * cnt:]
                    uvp = [uv[2 * j:2 * j + 2] for j in range(cnt)]
                    if cnt >= 3:
                        idx = [idx[0]] + idx[1:][::-1]; uvp = [uvp[0]] + uvp[1:][::-1]
                    out.append("\t%s %d %s %s%s" % (flags, cnt, " ".join(idx), " ".join(x for p in uvp for x in p), (" " + " ".join(rest)) if rest else ""))
            i += n
            continue
        out.append(l); i += 1
    open(fn, "w", encoding="latin-1", newline="\n").write("\n".join(out))


n = 0
for fn in sorted(glob.glob(os.path.join(BD, "mfp_*.pie"))):
    mirror(fn); n += 1
P = json.load(open(os.path.join(MD, "parts.json")))
fxm = set()
for d in P["parts"]:
    for k in ("fx", "eye"):
        e = d.get(k)
        if isinstance(e, dict) and isinstance(e.get("pos"), list) and len(e["pos"]) == 3:
            e["pos"][2] = -e["pos"][2]
            if k == "fx" and e.get("model"): fxm.add(e["model"])
P["mirrored"] = 1
json.dump(P, open(os.path.join(MD, "parts.json"), "w"))
for m in sorted(fxm):
    f = os.path.join(EF, m)
    if os.path.exists(f): mirror(f); n += 1
print("Combot-Teile gespiegelt (MF linkshaendig -> WZ): %d Modelle, Anbauten %s" % (n, ", ".join(sorted(fxm))))
