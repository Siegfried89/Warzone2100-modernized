"""sandbaglow.py OUT [--dry] - (Wunsch 20.11. 02:13 "Die Sandsaecke ueberall niedriger machen um 20% (nur die Sandsaecke an sich)"):
in allen selbst gebauten Modellen, deren Flaechen das Sandsack-Muster tragen (Atlas page-431-trench: Streifen links oben und rechts oben;
nicht die Original-Moerser-/Raketenstellungen), werden die Sandsack-Ecken ueber dem Boden auf 80 % ihrer Hoehe gesetzt. Was auf den Saecken liegt (Bretter, Dach,
Planen ueber Graeben), rutscht um dasselbe Mass mit herunter; Waffen-Anschlusspunkte auf der Sandsack-Krone ebenso. Boden, Gruben-
Inneres und alles unter y = 0 bleibt, wie es ist. Laeuft am Ende (nach allen Skripten, die Sandsack-Modelle schreiben)."""
import sys, os, glob, re
OUT = sys.argv[1]
DRY = "--dry" in sys.argv
F = 0.8
# Sandsack-Bereiche je Seite (normierte UV: u0, v0, u1, v1)
# (20.11. 02:36 "Die Scavenger-Moersergruben und Raketenstellungen (vanilla) NICHT kleiner machen. NUR deine selber gemachten
# Sandsackgrabenstellungen und Graeben."): nur der eigene Graben-Atlas page-431 (Graeben, Gruben, Nester, Sandsackmauer)
REG = {"page-431-trench.png": [(1 / 512, 1 / 512, 55 / 512, 123 / 512), (400 / 512, 2 / 512, 508 / 512, 266 / 512)]}


def parse(text):
    lines = text.replace("\r", "").split("\n")
    return lines


def process(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    tex = None; ver = 3
    for l in L:
        w = l.split()
        if w[:1] == ["PIE"]: ver = int(w[1])
        if w[:1] == ["TEXTURE"]: tex = w[2]; tw, th = (int(w[3]) or 1, int(w[4]) or 1) if len(w) >= 5 else (1, 1)
    if tex is None:
        return None
    key = next((k for k in REG if k.lower() == tex.lower()), None)
    if key is None:
        return None
    regs = REG[key]
    out = list(L); i = 0; changed = 0; info = []
    while i < len(L):
        w = L[i].split()
        if w[:1] == ["POINTS"]:
            n = int(w[1]); p0 = i + 1
            pts = [[float(x) for x in L[p0 + k].split()[:3]] for k in range(n)]
            # Polygone dieser Stufe suchen
            j = p0 + n
            while j < len(L) and L[j].split()[:1] not in (["POLYGONS"],):
                j += 1
            if j >= len(L):
                break
            m = int(L[j].split()[1]); polys = []
            for k in range(m):
                v = L[j + 1 + k].split(); nv = int(v[1])
                ids = [int(x) for x in v[2:2 + nv]]; uv = [float(x) for x in v[2 + nv:2 + 3 * nv]]
                if ver == 2:
                    uv = [uv[q] / (tw if q % 2 == 0 else th) for q in range(len(uv))]
                polys.append((ids, uv))
            sb = set()
            for ids, uv in polys:
                cu = sum(uv[0::2]) / len(ids); cv = sum(uv[1::2]) / len(ids)
                if any(r[0] <= cu <= r[2] and r[1] <= cv <= r[3] for r in regs):
                    sb.update(ids)
            if sb:
                keyp = lambda p: (round(p[0], 2), round(p[1], 2), round(p[2], 2))
                sbpos = {keyp(pts[q]) for q in sb}
                top = max(pts[q][1] for q in sb)
                xs = [pts[q][0] for q in sb]; zs = [pts[q][2] for q in sb]
                x0, x1, z0, z1 = min(xs) - 4, max(xs) + 4, min(zs) - 4, max(zs) + 4
                drop = top * (1 - F)
                for q, p in enumerate(pts):
                    if p[1] <= 0:
                        continue
                    if q in sb or keyp(p) in sbpos:
                        p[1] = p[1] * F; changed += 1
                    elif p[1] >= top * 0.85 and x0 <= p[0] <= x1 and z0 <= p[2] <= z1:
                        p[1] = p[1] - drop; changed += 1          # liegt auf den Saecken
                for k in range(n):
                    rest = L[p0 + k].split()[3:]
                    out[p0 + k] = "\t" + " ".join(("%.3f" % c).rstrip("0").rstrip(".") if "." in ("%.3f" % c) else "%d" % c for c in pts[k]) + ((" " + " ".join(rest)) if rest else "")
                # Anschlusspunkte (x, y=vor/zurueck, z=Hoehe) auf der Krone mitnehmen
                c = j + 1 + m
                while c < len(L) and L[c].split()[:1] not in (["LEVEL"],):
                    if L[c].split()[:1] == ["CONNECTORS"]:
                        nc = int(L[c].split()[1])
                        for k in range(nc):
                            v = L[c + 1 + k].split()
                            if len(v) >= 3 and float(v[2]) >= top * 0.7:
                                v[2] = "%g" % round(float(v[2]) - drop, 2); out[c + 1 + k] = "\t" + " ".join(v)
                        break
                    c += 1
                info.append((len(sb), round(top, 1)))
            i = j + 1 + m
            continue
        i += 1
    if changed and not DRY:
        open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out))
    return info if changed else None


n = 0; rep = []
for d in ("structs", "components/bodies", "components/weapons", "features", "misc", "effects"):
    for f in sorted(glob.glob(os.path.join(OUT, d, "*.pie")) + glob.glob(os.path.join(OUT, d, "*.PIE"))):
        r = process(f)
        if r:
            n += 1; rep.append((os.path.basename(f), r))
print("Sandsaecke 20%% niedriger: %d Modelle%s" % (n, " (Probelauf)" if DRY else ""))
if DRY:
    for f, r in rep[:400]:
        print("  ", f, r)
