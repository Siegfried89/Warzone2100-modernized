"""mfsmooth.py OUT [LEVELS] - (Wunsch 19.11. 23:00 "die Combots sehen immer noch katastrophal aus ... Ich hab das nicht SO schlecht
(Polygone) in Erinnerung"): die Original-MF-Combotteile (components/bodies/mfp_*.pie und die Beute-Kopien features/mfp_*.pie) werden
weicher und runder - es bleiben die Teile aus den MF-Dateien des Nutzers, nur weniger eckig:
 1. glatte Normalen: je Ecke der Mittelwert der Flaechennormalen aller Nachbarflaechen, die weniger als CREASE Grad abknicken
    (harte Kanten an Panzerplatten bleiben hart) -> NORMALS-Abschnitt (PIE 3), die Engine schattiert dann weich statt facettiert
 2. gewoelbte Unterteilung (PN-Dreiecke, LEVELS Stufen, je Stufe aus 1 Dreieck 4): neue Kantenmitte liegt auf der Kurve, die die
    Normalen an beiden Enden vorgeben - an weichen Kanten gewoelbt, an harten Kanten gerade (so entstehen keine Risse);
    Texturkoordinaten linear (die Bemalung bleibt, wo sie war)
Laeuft NACH allen Skripten, die mfp_*.pie schreiben oder kopieren (mfparts.py, conceptarms.py)."""
import sys, os, glob, math
import numpy as np

OUT = sys.argv[1]
LEVELS = int(sys.argv[2]) if len(sys.argv) > 2 else 1
CREASE = float(os.environ.get("MF_CREASE", "80"))   # Grad: staerker abknickende Nachbarflaechen bilden eine harte Kante (20.11. 65 -> 80: runder wie auf den MF-Bildern)
COS_CREASE = math.cos(math.radians(CREASE))


def parse(text):
    lines = text.replace("\r", "").split("\n")
    head, levels, cur, i = [], [], None, 0
    while i < len(lines):
        w = lines[i].split()
        if w and w[0] == "LEVEL":
            cur = {"pts": [], "polys": [], "tail": []}; levels.append(cur)
        elif cur is None:
            head.append(lines[i])
        elif w and w[0] == "POINTS":
            n = int(w[1]); cur["pts"] = [[float(x) for x in lines[i + 1 + k].split()[:3]] for k in range(n)]; i += n
        elif w and w[0] == "NORMALS":
            i += int(w[1])                     # alte Normalen verwerfen (werden neu berechnet)
        elif w and w[0] == "POLYGONS":
            n = int(w[1])
            for k in range(n):
                v = lines[i + 1 + k].split(); nv = int(v[1])
                cur["polys"].append((v[0], [int(x) for x in v[2:2 + nv]], [float(x) for x in v[2 + nv:2 + 3 * nv]]))
            i += n
        elif w:
            cur["tail"].append(lines[i])
            if w[0] in ("CONNECTORS", "ANIMOBJECT"):
                n = int(w[1]) if w[0] == "CONNECTORS" else int(w[3])
                cur["tail"] += lines[i + 1:i + 1 + n]; i += n
        i += 1
    return head, levels


def fmt(v):
    s = ("%.3f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def smooth_level(lv):
    P = np.array(lv["pts"], float)
    tris = []                                   # (flag, [i,j,k], [(u,v)x3])
    for fl, idx, uv in lv["polys"]:
        for a in range(1, len(idx) - 1):        # Vielecke als Faecher
            c = [0, a, a + 1]
            tris.append((fl, [idx[q] for q in c], [(uv[2 * q], uv[2 * q + 1]) for q in c]))
    if not tris:
        return None
    # Flaechennormalen (Reihenfolge wie die Engine: (p1-p0) x (p2-p0))
    FN, FA = [], []
    for _, (a, b, c), _ in tris:
        n = np.cross(P[b] - P[a], P[c] - P[a]); ln = np.linalg.norm(n)
        FN.append(n / ln if ln > 1e-9 else np.array([0.0, 1.0, 0.0])); FA.append(ln)
    FN = np.array(FN)
    # Ecken nach Lage zusammenfassen (Punkte sind teils doppelt)
    key = {}
    pos_id = np.zeros(len(P), int)
    for i, p in enumerate(P):
        k = (round(p[0], 3), round(p[1], 3), round(p[2], 3))
        pos_id[i] = key.setdefault(k, len(key))
    corners = {}
    for t, (_, idx, _) in enumerate(tris):
        for q in range(3):
            corners.setdefault(pos_id[idx[q]], []).append((t, q))
    # Eckennormale je (Dreieck, Ecke): Mittel der nicht zu stark abknickenden Nachbarn, gewichtet mit Flaeche x Eckwinkel
    CN = np.zeros((len(tris), 3, 3))
    for t, (_, idx, _) in enumerate(tris):
        for q in range(3):
            acc = np.zeros(3)
            for (t2, q2) in corners[pos_id[idx[q]]]:
                if FN[t2] @ FN[t] < COS_CREASE:
                    continue
                i0, i1, i2 = tris[t2][1][q2], tris[t2][1][(q2 + 1) % 3], tris[t2][1][(q2 + 2) % 3]
                e1, e2 = P[i1] - P[i0], P[i2] - P[i0]
                l1, l2 = np.linalg.norm(e1), np.linalg.norm(e2)
                ang = math.acos(max(-1.0, min(1.0, float(e1 @ e2) / (l1 * l2)))) if l1 > 1e-9 and l2 > 1e-9 else 0.0
                acc += FN[t2] * ang
            ln = np.linalg.norm(acc)
            CN[t, q] = acc / ln if ln > 1e-9 else FN[t]
    # Unterteilung
    pts = [tuple(p) for p in P]
    cur = []
    for t, (fl, idx, uv) in enumerate(tris):
        cur.append((fl, [pts[i] for i in idx], [np.array(CN[t, q]) for q in range(3)], list(uv)))
    for _ in range(LEVELS):
        # Kanten-Mittelpunkte: gleiche Kante (nach Lage) mit gleichen Endnormalen auf beiden Seiten -> gewoelbt, sonst gerade
        edge_norms = {}
        def ek(p, q):
            a = (round(p[0], 4), round(p[1], 4), round(p[2], 4)); b = (round(q[0], 4), round(q[1], 4), round(q[2], 4))
            return (a, b) if a <= b else (b, a)
        for fl, V, N, UV in cur:
            for a in range(3):
                b = (a + 1) % 3
                k = ek(V[a], V[b])
                na, nb = (N[a], N[b]) if (round(V[a][0], 4), round(V[a][1], 4), round(V[a][2], 4)) == k[0] else (N[b], N[a])
                edge_norms.setdefault(k, []).append((na, nb))
        def smooth_edge(k):
            lst = edge_norms[k]
            if len(lst) < 2:
                return True                     # offene Kante (Rand): gewoelbt
            n0a, n0b = lst[0]
            return all(np.linalg.norm(na - n0a) < 1e-3 and np.linalg.norm(nb - n0b) < 1e-3 for na, nb in lst[1:])
        nxt = []
        for fl, V, N, UV in cur:
            M, MN, MUV = [], [], []
            for a in range(3):
                b = (a + 1) % 3
                pa, pb = np.array(V[a]), np.array(V[b])
                mid = (pa + pb) / 2
                if smooth_edge(ek(V[a], V[b])):
                    wab = float((pb - pa) @ N[a]); wba = float((pa - pb) @ N[b])
                    mid = mid - (wab * N[a] + wba * N[b]) / 8.0
                n = N[a] + N[b]; ln = np.linalg.norm(n)
                M.append(tuple(mid)); MN.append(n / ln if ln > 1e-9 else N[a])
                MUV.append(((UV[a][0] + UV[b][0]) / 2, (UV[a][1] + UV[b][1]) / 2))
            # 4 Dreiecke (Ecke 0, 1, 2 und Mitte), Umlaufsinn wie das Original
            nxt.append((fl, [V[0], M[0], M[2]], [N[0], MN[0], MN[2]], [UV[0], MUV[0], MUV[2]]))
            nxt.append((fl, [M[0], V[1], M[1]], [MN[0], N[1], MN[1]], [MUV[0], UV[1], MUV[1]]))
            nxt.append((fl, [M[2], M[1], V[2]], [MN[2], MN[1], N[2]], [MUV[2], MUV[1], UV[2]]))
            nxt.append((fl, [M[0], M[1], M[2]], [MN[0], MN[1], MN[2]], [MUV[0], MUV[1], MUV[2]]))
        cur = nxt
    # Punkte zusammenfassen
    pmap, plist = {}, []
    polys, norms = [], []
    for fl, V, N, UV in cur:
        ids = []
        for v in V:
            k = (round(v[0], 3), round(v[1], 3), round(v[2], 3))
            if k not in pmap:
                pmap[k] = len(plist); plist.append(k)
            ids.append(pmap[k])
        if len(set(ids)) < 3:
            continue
        polys.append((fl, ids, UV)); norms.append(N)
    return plist, polys, norms


def write(path, head, levels_out, tails):
    L = [h for h in head if h.strip()]
    L = [("PIE 3" if h.startswith("PIE ") else h) for h in L]
    for k, ((plist, polys, norms), tail) in enumerate(zip(levels_out, tails)):
        L.append("LEVEL %d" % (k + 1))
        L.append("POINTS %d" % len(plist))
        L += ["\t%s %s %s" % (fmt(p[0]), fmt(p[1]), fmt(p[2])) for p in plist]
        L.append("NORMALS %d" % len(norms))
        # Engine-Konvention (pie_SurfaceNormal3fv): n = (p3-p1) x (p2-p1) - also umgekehrt zu (p2-p1) x (p3-p1)
        L += ["\t" + " ".join("%.4f %.4f %.4f" % (-n[0], -n[1], -n[2]) for n in N) for N in norms]
        L.append("POLYGONS %d" % len(polys))
        for fl, ids, UV in polys:
            L.append("\t%s 3 %d %d %d %s" % (fl, ids[0], ids[1], ids[2], " ".join("%.5f %.5f" % (u, v) for u, v in UV)))
        L += tail
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(L) + "\n")


files = sorted(glob.glob(os.path.join(OUT, "components", "bodies", "mfp_*.pie")) + glob.glob(os.path.join(OUT, "features", "mfp_*.pie")))
# (23:00) abgeschlagene Teile liegen als Merkmal auf dem Boden: so gross wie am Combot im Spiel (parts.json "show")
try:
    SHOW = float(__import__("json").load(open(os.path.join(OUT, "mfmodular", "parts.json"))).get("show", 1.0))
except Exception:
    SHOW = 1.0
n_in = n_out = done = 0
for f in files:
    head, levels = parse(open(f, encoding="latin-1").read())
    if not levels or not any(h.startswith("PIE 3") or h.startswith("PIE 2") for h in head):
        continue
    outs, tails = [], []
    ok = True
    is_feature = os.sep + "features" + os.sep in f
    for lv in levels:
        if is_feature and SHOW != 1.0:
            lv["pts"] = [[c * SHOW for c in p] for p in lv["pts"]]
        r = smooth_level(lv)
        if r is None or len(r[1]) > 8000:
            ok = False; break
        n_in += len(lv["polys"]); n_out += len(r[1])
        outs.append(r); tails.append(lv["tail"])
    if not ok:
        continue
    write(f, head, outs, tails)
    done += 1
print("MF-Combotteile geglaettet: %d Dateien, %d -> %d Dreiecke (Stufen %d, harte Kante ab %d Grad)" % (done, n_in, n_out, LEVELS, CREASE))
