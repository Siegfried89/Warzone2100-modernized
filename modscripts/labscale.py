"""labscale.py OUT - (Wunsch 23.11. 18:38 "Die Fabrik und die zwei Labore sind viel zu klein und nicht in Scavenger-Standardgroesse")
Die baubaren Vanilla-Kartengebaeude A0LabHeavyWeapons / A0LabIndirect / A0LabLaserOptics / A0OldFactory benutzten die im Mod halbierten
Merkmal-Modelle (Karten-Deko). Die Scavenger-Gebaeude haben Vanilla-Groesse - darum bekommen diese Bauwerke eigene, doppelt so grosse
Kopien (structs/modbig_*.pie, alle Ebenen samt Leucht-Ebenen und Anschluessen) und wieder die Vanilla-Grundflaeche 2 x 2.
Die Merkmale auf den Karten bleiben unveraendert.
(29.11. 00:25 "Die Labore der scavengers sind viel zu gross im vergleich zu den normalen scav gebaeuden ... Warum sind die jetzt
wieder riesig?"): x2 = Vanilla-Groesse war 3x so hoch wie Scav-Fabrik/-Generator/-Forschung (h 1,7 gegen 0,55-0,62). Jetzt x1,4
(70 % Vanilla, etwa Scav-Gebaeudegroesse) und Grundflaeche nach Modellgroesse: bis 1,25 Kacheln 1x1, sonst 2x2.
NACH glowlevels.py (die Leucht-Ebenen der Labore werden mitkopiert), VOR pie4fix.py / ktx2pack.py.   labscale.py OUT"""
import sys, os, json

OUT = sys.argv[1]
K = 1.4
ITEMS = (("A0LabHeavyWeapons", "hvyweplab.pie"), ("A0LabIndirect", "indlab.pie"), ("A0LabLaserOptics", "lasoptlab.pie"),
         ("A0OldFactory", "mifactry.pie"))


def find(name):
    for d in ("structs", "features"):
        p = os.path.join(OUT, d, name)
        if os.path.exists(p): return p
        for f in os.listdir(os.path.join(OUT, d)):
            if f.lower() == name.lower(): return os.path.join(OUT, d, f)
    return None


def scale_pie(text, k):
    L = text.replace("\r", "").split("\n")
    out, left, mode = [], 0, None
    for l in L:
        t = l.split()
        if t and t[0] in ("POINTS", "CONNECTORS") and len(t) == 2:
            mode, left = t[0], int(t[1]); out.append(l); continue
        if left > 0 and t:
            left -= 1
            vals = t[:3]
            is_int = all(v.lstrip("-").isdigit() for v in vals)
            if is_int and mode == "CONNECTORS":
                sv = [str(int(round(int(v) * k))) for v in vals]
            else:
                sv = ["%.4f" % (float(v) * k) for v in vals]
            out.append("\t" + " ".join(sv + t[3:]))
            continue
        out.append(l)
    return "\n".join(out)


def extent(text):
    """Breite/Tiefe (Kacheln) der Punkte aller Ebenen"""
    xs, zs, left = [], [], 0
    for l in text.replace("\r", "").split("\n"):
        t = l.split()
        if t and t[0] in ("POINTS", "CONNECTORS") and len(t) == 2:
            left = int(t[1]) if t[0] == "POINTS" else 0; continue
        if left > 0 and t:
            left -= 1; xs.append(float(t[0])); zs.append(float(t[2]))
    return ((max(xs) - min(xs)) / 128.0, (max(zs) - min(zs)) / 128.0) if xs else (1.0, 1.0)


S = json.load(open(os.path.join(OUT, "stats", "structure.json"), encoding="utf-8"))
done = []
for sid, model in ITEMS:
    if sid not in S: continue
    src = find(model)
    if src is None: print("labscale: Modell fehlt", model); continue
    dst_name = "modbig_" + os.path.basename(src).lower()
    txt = open(src, encoding="latin-1").read()
    open(os.path.join(OUT, "structs", dst_name), "w", encoding="latin-1", newline="").write(scale_pie(txt, K))
    S[sid]["structureModel"] = [dst_name]
    ext = tuple(e * K for e in extent(txt))
    S[sid]["width"] = 1 if ext[0] <= 1.25 else 2
    S[sid]["breadth"] = 1 if ext[1] <= 1.25 else 2
    done.append(sid)
json.dump(S, open(os.path.join(OUT, "stats", "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Labore/Fabrik in Scav-Groesse (x%.1f): %s" % (K, ", ".join("%s %dx%d" % (d, S[d]["width"], S[d]["breadth"]) for d in done)))
