"""mfretex.py OUT - (Wunsch 19.11. 23:59 "Konzentriere dich lieber auf die Verbesserung unserer MF-Modelle ... verbessere sie noch sehr
viel weiter. Die Texturen und UV auch nach dem Screenshot ausrichten."): neue Texturen fuer die Original-MF-Combotteile.
Die MF-Teile benutzen winzige Kacheln (32 x 32), die mehrfach wiederholt ueber die Flaechen gelegt sind - darin laesst sich keine echte
Tiefe malen. Je Teil (Torso+Kopf, Beine, Arm) entsteht deshalb eine eigene Textur mit EINDEUTIGEN Texturkoordinaten:
 1. UV neu: die Dreiecke werden nach ihrer Blickrichtung (6 Seiten) zu zusammenhaengenden Inseln gruppiert und senkrecht projiziert -
    gleiche Pixeldichte ueberall, nichts gestreckt, nichts doppelt belegt; Inseln dicht gepackt. Die Rueckseiten (MF-Teile sind
    beidseitig) bekommen dieselben Koordinaten wie ihre Vorderseite.
 2. Farbe: die bisherige MF-Bemalung (schon in den Farben vom Bild des Nutzers, mfparts.py) wird an jeder Stelle uebernommen
 3. Tiefe eingebacken wie auf den vorberechneten Bildern: Umgebungsverdeckung (Fugen, Ecken, Kehlen dunkler - je Ecke mit Strahlen
    gegen das ganze Teil), helle Kanten an aussen liegenden harten Kanten (wie abgestossener Lack), dunkle Kehlen innen, leichter
    Verlauf von oben (Himmelslicht) nach unten
 4. Glanzkarte ebenso uebertragen, in Fugen gedaempft, an Kanten heller
 5. die Beute-Teile (features/mfp_*.pie, gleiche Dreiecke) bekommen dieselbe neue Textur
Laeuft NACH gdiwalker.py/conceptarms.py und VOR mfsmooth.py (die Unterteilung uebernimmt die neuen Texturkoordinaten)."""
import sys, os, json, math
import numpy as np
import cv2
from PIL import Image

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages"); MD = os.path.join(OUT, "mfmodular")
FD = os.path.join(OUT, "features")
PAGE0 = 1500
RAYS = 32
SIZE = {"torso": 1024, "leg": 1024, "arm": 512}   # (20.11. 00:54 "alles ist viel hochaufloesender") vorher 512/512/256; Glanz- und Normalenkarte halb so gross
FILL = 0.66
COS_CREASE = math.cos(math.radians(80))   # wie mfsmooth: bis hier gilt eine Flaeche als weich gerundet
EDGE_DEG = 52                              # ab diesem Knick: Lichtkante bzw. dunkle Kehle
EDGE_W = 0.38                              # Breite der Lichtkante in Welteinheiten
EDGE_LIGHT, EDGE_DARK, AO_STR = 0.26, 0.38, 0.62
NM_STR = 1.6                               # Tiefe der Rillen in der Normalenkarte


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
            i += int(w[1])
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


def hemisphere(n):
    """feste, gleichmaessig verteilte Richtungen (kosinusgewichtet) um +z"""
    out = []
    ga = math.pi * (3 - math.sqrt(5))
    for k in range(n):
        r = math.sqrt((k + 0.5) / n); a = k * ga
        x, y = r * math.cos(a), r * math.sin(a); z = math.sqrt(max(0.0, 1 - x * x - y * y))
        out.append((x, y, z))
    return np.array(out)


HEMI = hemisphere(RAYS)


def basis(nrm):
    n = nrm / (np.linalg.norm(nrm) + 1e-12)
    a = np.array([1.0, 0, 0]) if abs(n[0]) < 0.9 else np.array([0, 1.0, 0])
    t = np.cross(n, a); t /= np.linalg.norm(t); b = np.cross(n, t)
    return np.stack([t, b, n], axis=1)


def occlusion(origins, normals, V0, E1, E2, maxd):
    """Verdeckung je Ursprung (0 frei .. 1 zu), Moeller-Trumbore gegen alle Dreiecke des Teils, nahe Treffer zaehlen mehr"""
    res = np.zeros(len(origins))
    for k in range(len(origins)):
        D = HEMI @ basis(normals[k]).T                               # (R,3)
        O = origins[k][None, :]
        p = np.cross(D[:, None, :], E2[None, :, :])                  # (R,T,3)
        det = (E1[None, :, :] * p).sum(-1)
        ok = np.abs(det) > 1e-9
        inv = np.where(ok, 1.0 / np.where(ok, det, 1.0), 0.0)
        tv = O[:, None, :] - V0[None, :, :]
        u = (tv * p).sum(-1) * inv
        q = np.cross(tv, E1[None, :, :])
        v = (D[:, None, :] * q).sum(-1) * inv
        t = (E2[None, :, :] * q).sum(-1) * inv
        hit = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 1e-4) & (t < maxd)
        tmin = np.where(hit, t, np.inf).min(axis=1)
        w = np.where(np.isfinite(tmin), 1.0 - 0.6 * np.clip(tmin / maxd, 0, 1), 0.0)
        res[k] = w.mean()
    return res


def sample(img, uv):
    """bilineare Abtastung, uv normiert (N,2), Kacheln wiederholt"""
    H, W = img.shape[:2]
    x = (uv[:, 0] % 1.0) * W - 0.5; y = (uv[:, 1] % 1.0) * H - 0.5
    x = np.clip(x, 0, W - 1.001); y = np.clip(y, 0, H - 1.001)
    x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int); fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
    I = img.reshape(H, W, -1).astype(np.float32)
    return I[y0, x0] * (1 - fx) * (1 - fy) + I[y0, x0 + 1] * fx * (1 - fy) + I[y0 + 1, x0] * (1 - fx) * fy + I[y0 + 1, x0 + 1] * fx * fy


def pack(sizes, S, pad=2):
    order = sorted(range(len(sizes)), key=lambda i: (-sizes[i][1], -sizes[i][0]))
    x = y = rowh = 0; out = [None] * len(sizes)
    for i in order:
        w, h = sizes[i]
        if w + 2 * pad > S:
            return None
        if x + w + 2 * pad > S:
            x = 0; y += rowh; rowh = 0
        if y + h + 2 * pad > S:
            return None
        out[i] = (x + pad, y + pad); x += w + 2 * pad; rowh = max(rowh, h + 2 * pad)
    return out


def pkey(p):
    return (round(p[0], 3), round(p[1], 3), round(p[2], 3))


def analyse(pd, cache):
    """Dreiecke einer Teil-Datei: Vorderseiten (prim), Rueckseiten-Zuordnung, Aussen-Normale, Verdeckung je Ecke, Kanten"""
    P = np.array(pd["lv"]["pts"], float)
    tris = []
    for fl, idx, uv in pd["lv"]["polys"]:
        if len(idx) < 3:
            continue
        for a in range(1, len(idx) - 1):
            c = [0, a, a + 1]
            tris.append((fl, [idx[q] for q in c], [(uv[2 * q], uv[2 * q + 1]) for q in c]))
    if not tris:
        return None
    K = [[pkey(P[i]) for i in t[1]] for t in tris]
    # Rueckseiten (gleiche drei Lagen, umgekehrter Umlauf) und Doppelte -> UV der ersten Flaeche
    seen = {}; twin_of = [-1] * len(tris)
    for t, k in enumerate(K):
        s = frozenset(k)
        if len(s) < 3:
            twin_of[t] = -2; continue                                # entartet
        if s in seen:
            twin_of[t] = seen[s]; continue
        seen[s] = t
    prim = [t for t in range(len(tris)) if twin_of[t] == -1]
    V = np.array([[P[i] for i in tris[t][1]] for t in prim])          # (n,3,3)
    N = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0]); ln = np.linalg.norm(N, axis=1)
    N = N / np.maximum(ln, 1e-12)[:, None]
    diag = float(np.linalg.norm(P.max(0) - P.min(0))) + 1e-6
    V0 = V[:, 0]; E1 = V[:, 1] - V[:, 0]; E2 = V[:, 2] - V[:, 0]
    CEN = V.mean(axis=1)
    ck = json.dumps([pd["name"], len(prim), round(float(V.sum()), 2), RAYS, 2])
    hit = cache.get(ck)
    # 1. Aussenseite je Flaeche: die von der Flaechenmitte aus weniger verdeckte Seite
    if hit and len(hit[0]) == len(prim):
        side = np.array(hit[0])
    else:
        oc_p = occlusion(CEN + N * diag * 0.006, N, V0, E1, E2, diag * 0.40)
        oc_m = occlusion(CEN - N * diag * 0.006, -N, V0, E1, E2, diag * 0.40)
        side = np.where(oc_p <= oc_m, 1, -1)
    ON = N * side[:, None]
    # 2. weiche Eckennormalen (wie mfsmooth: Nachbarn bis CREASE Grad, gewichtet mit dem Eckwinkel)
    corners = {}
    for i, t in enumerate(prim):
        for q in range(3):
            corners.setdefault(K[t][q], []).append((i, q))
    SN = np.zeros((len(prim), 3, 3))
    for i, t in enumerate(prim):
        for q in range(3):
            acc = np.zeros(3)
            for (j, q2) in corners[K[t][q]]:
                if float(ON[j] @ ON[i]) < COS_CREASE:
                    continue
                e1 = V[j, (q2 + 1) % 3] - V[j, q2]; e2 = V[j, (q2 + 2) % 3] - V[j, q2]
                l1, l2 = np.linalg.norm(e1), np.linalg.norm(e2)
                ang = math.acos(max(-1.0, min(1.0, float(e1 @ e2) / (l1 * l2)))) if l1 > 1e-9 and l2 > 1e-9 else 0.0
                acc += ON[j] * ang
            ln_ = np.linalg.norm(acc)
            SN[i, q] = acc / ln_ if ln_ > 1e-9 else ON[i]
    # 3. Verdeckung je Ecke (gleiche Lage + gleiche weiche Normale = derselbe Wert -> keine Spruenge an Dreieckskanten)
    origins, nrms, slots = [], [], {}
    for i, t in enumerate(prim):
        for q in range(3):
            kk = K[t][q] + tuple(np.round(SN[i, q], 2))
            if kk not in slots:
                slots[kk] = len(origins)
                origins.append(V[i, q] + SN[i, q] * diag * 0.006 + (CEN[i] - V[i, q]) * 0.02); nrms.append(SN[i, q])
    if hit and len(hit[0]) == len(prim) and len(hit[1]) == len(origins):
        occ = np.array(hit[1])
    else:
        occ = occlusion(np.array(origins), np.array(nrms), V0, E1, E2, diag * 0.40)
        cache[ck] = [[int(x) for x in side], [round(float(x), 4) for x in occ]]
    AO = np.zeros((len(prim), 3))
    for i, t in enumerate(prim):
        for q in range(3):
            AO[i, q] = occ[slots[K[t][q] + tuple(np.round(SN[i, q], 2))]]
    # 4. harte Kanten (zwischen Vorderseiten, ab EDGE_DEG Knick): aussen liegend (+1, Lichtkante) / innen liegend (-1, dunkle Kehle)
    emap = {}
    for i, t in enumerate(prim):
        k = K[t]
        for q in range(3):
            a, b = k[q], k[(q + 1) % 3]
            emap.setdefault((a, b) if a <= b else (b, a), []).append((i, q))
    EDGE = np.zeros((len(prim), 3))
    nb = [set() for _ in prim]
    cos_e = math.cos(math.radians(EDGE_DEG))
    for lst in emap.values():
        for (i, q) in lst:
            for (j, q2) in lst:
                if j == i:
                    continue
                nb[i].add(j)
                if float(ON[i] @ ON[j]) > cos_e:
                    continue
                convex = float((CEN[j] - CEN[i]) @ ON[i]) < 0
                if convex:
                    EDGE[i, q] = 1.0
                elif EDGE[i, q] <= 0:
                    EDGE[i, q] = -1.0
    return dict(P=P, tris=tris, K=K, twin_of=twin_of, prim=prim, V=V, N=N, ON=ON, AO=AO, EDGE=EDGE, nb=nb)


def charts(td):
    """Inseln: gleiche Hauptrichtung der Aussennormale + ueber Kanten verbunden + nicht zu stark abknickend"""
    ON = td["ON"]; n = len(ON)
    lab = []
    for i in range(n):
        k = int(np.argmax(np.abs(ON[i]))); lab.append((k, 1 if ON[i][k] >= 0 else -1))
    par = list(range(n))

    def fnd(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    for i in range(n):
        for j in td["nb"][i]:
            if lab[i] == lab[j] and float(ON[i] @ ON[j]) > 0.35:
                par[fnd(i)] = fnd(j)
    g = {}
    for i in range(n):
        g.setdefault(fnd(i), []).append(i)
    return [(m, lab[m[0]]) for m in g.values()]


def project(V, k, s):
    """senkrechte Projektion auf die Ebene quer zur Achse k, Blick von aussen (Seite s), Bildzeile nach unten = -y"""
    if k == 0:
        a, b = V[..., 2] * (-s), -V[..., 1]
    elif k == 2:
        a, b = V[..., 0] * s, -V[..., 1]
    else:
        a, b = V[..., 0], V[..., 2] * s
    return np.stack([a, b], axis=-1)


def raster(px, S):
    (ax, ay), (bx, by), (cx, cy) = px
    x0, y0 = max(0, int(math.floor(px[:, 0].min())) - 1), max(0, int(math.floor(px[:, 1].min())) - 1)
    x1, y1 = min(S - 1, int(math.ceil(px[:, 0].max())) + 1), min(S - 1, int(math.ceil(px[:, 1].max())) + 1)
    if x1 < x0 or y1 < y0:
        return None
    gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
    den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
    if abs(den) < 1e-9:
        return None
    w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
    w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
    w2 = 1 - w0 - w1
    # Abstand (Pixel) zu Kante q = zwischen Ecke q und q+1, gegenueber Ecke q+2; negativ = ausserhalb
    lens = [math.hypot(*(px[(q + 1) % 3] - px[q])) for q in range(3)]
    h = abs(den)
    d = np.stack([w2 * h / max(lens[0], 1e-6), w0 * h / max(lens[1], 1e-6), w1 * h / max(lens[2], 1e-6)], -1)
    dmin = d.min(-1)
    m = dmin >= -0.85                                    # Pixelmitte im Dreieck oder knapp daneben (Saum)
    if not m.any():
        return None
    W3 = np.clip(np.stack([w0[m], w1[m], w2[m]], -1), -0.3, 1.3)
    return gx[m].astype(int), gy[m].astype(int), W3, d[m], dmin[m]


def process_part(part, page_no, cache):
    pies = []
    for name in part["pies"]:
        f = os.path.join(BD, name)
        if not os.path.exists(f):
            pies.append(None); continue
        head, lv = parse(open(f, encoding="latin-1").read())
        tex = next((h.split()[2] for h in head if h.startswith("TEXTURE")), None)
        spm = next((h.split()[2] for h in head if h.startswith("SPECULARMAP")), None)
        if len(lv) != 1 or tex is None or "-mfp" not in tex or not os.path.exists(os.path.join(TP, tex)):
            pies.append(None); continue
        pies.append(dict(name=name, f=f, head=head, lv=lv[0], tex=tex, spm=spm))
    if not any(pies):
        return None
    TD = [analyse(pd, cache) if pd else None for pd in pies]
    allc = []
    for pi, td in enumerate(TD):
        if td is None:
            continue
        for mem, (k, s) in charts(td):
            Q = project(td["V"][mem], k, s)
            mn = Q.reshape(-1, 2).min(0); mx = Q.reshape(-1, 2).max(0)
            allc.append(dict(pi=pi, mem=mem, Q=Q - mn, ext=mx - mn))
    if not allc:
        return None
    S = SIZE.get(part["kind"], 256)
    area = sum(float((c["ext"][0] + 0.3) * (c["ext"][1] + 0.3)) for c in allc)
    dens = math.sqrt(S * S * FILL / max(area, 1e-6))
    pos = None
    while pos is None and dens > 0.05:
        sizes = [(int(math.ceil(c["ext"][0] * dens)) + 2, int(math.ceil(c["ext"][1] * dens)) + 2) for c in allc]
        pos = pack(sizes, S)
        if pos is None:
            dens *= 0.96
    if pos is None:
        return None
    src_cache = {}

    def img(name):
        if name not in src_cache:
            fp = os.path.join(TP, name) if name else None
            src_cache[name] = np.array(Image.open(fp).convert("RGBA")) if fp and os.path.exists(fp) else None
        return src_cache[name]
    col = np.zeros((S, S, 3), np.float32); spc = np.zeros((S, S), np.float32)
    aob = np.zeros((S, S), np.float32); ep = np.zeros((S, S), np.float32); en = np.zeros((S, S), np.float32)
    alb = np.zeros((S, S), np.float32)                 # Deckkraft (MF-Index 0 = durchsichtig: Ausschnitte an Raketenflossen, Gittern ...)
    best = np.full((S, S), -9.0, np.float32)            # wer den Pixel weiter innen trifft, gewinnt ihn
    newuv = {}
    edge_w = max(1.2, EDGE_W * dens)                    # Breite der Lichtkanten in Pixeln
    for ci, c in enumerate(allc):
        pi = c["pi"]; td = TD[pi]; ox, oy = pos[ci]
        src = img(pies[pi]["tex"]); srs = img(pies[pi]["spm"])
        for n_, i in enumerate(c["mem"]):
            px = c["Q"][n_] * dens + np.array([ox + 1.0, oy + 1.0])
            newuv[(pi, i)] = px / S
            r = raster(px, S)
            if r is None:
                continue
            xx, yy, W3, dq, dmin = r
            win = dmin > best[yy, xx]
            if not win.any():
                continue
            xx, yy, W3, dq, dmin = xx[win], yy[win], W3[win], dq[win], dmin[win]
            t = td["prim"][i]
            uvp = W3 @ np.array(td["tris"][t][2])
            if src is not None:
                smp = sample(src, uvp); col[yy, xx] = smp[:, :3]; alb[yy, xx] = smp[:, 3]
            else:
                col[yy, xx] = 150.0; alb[yy, xx] = 255.0
            spc[yy, xx] = sample(srs, uvp)[:, 0] if srs is not None else 50.0
            aob[yy, xx] = np.clip(W3 @ td["AO"][i], 0, 1)
            E = td["EDGE"][i]
            p_ = np.zeros(len(xx), np.float32); n2 = np.zeros(len(xx), np.float32)
            for q in range(3):
                if E[q] == 0:
                    continue
                f = np.clip(1 - np.maximum(dq[:, q], 0) / edge_w, 0, 1) ** 1.6
                if E[q] > 0:
                    p_ = np.maximum(p_, f)
                else:
                    n2 = np.maximum(n2, f)
            ep[yy, xx] = p_; en[yy, xx] = n2; best[yy, xx] = dmin
    filled = best > -9.0
    # Farbe unter durchsichtigen Stellen = Farbe der naechsten deckenden Stelle (sonst schwarze Saeume an den Ausschnitten)
    opaque = filled & (alb >= 128)
    if opaque.any() and not opaque.all():
        _, lab0 = cv2.distanceTransformWithLabels((~opaque).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
        ys0, xs0 = np.nonzero(opaque)
        idx0 = np.zeros(lab0.max() + 1, np.int64); idx0[lab0[opaque]] = np.arange(len(ys0))
        si0 = idx0[lab0]; nm_ = ~opaque
        col[nm_] = col[ys0[si0[nm_]], xs0[si0[nm_]]]
    has_alpha = bool((alb[filled] < 128).any())   # nur echte Ausschnitte (die Engine verwirft Deckkraft <= 0,5)
    bufs = [col, spc, aob, ep, en, alb]
    for _ in range(10):                                  # Raender auffuellen (keine Naehte durch Mipmaps, Filter sehen keinen Hintergrund)
        if filled.all():
            break
        cnt = np.zeros((S, S), np.float32); accs = [np.zeros_like(x) for x in bufs]
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            sh = np.roll(np.roll(filled, dy, 0), dx, 1); cnt += sh
            for x, acc in zip(bufs, accs):
                r_ = np.roll(np.roll(x, dy, 0), dx, 1)
                acc += r_ * (sh[..., None] if x.ndim == 3 else sh)
        new = (~filled) & (cnt > 0)
        for x, acc in zip(bufs, accs):
            x[new] = acc[new] / (cnt[new][:, None] if x.ndim == 3 else cnt[new])
        filled |= new
    if not filled.all():                                 # Rest der Seite: Wert des naechsten belegten Pixels (keine harten Spruenge fuer die Filter)
        _, lab = cv2.distanceTransformWithLabels((~filled).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
        ys, xs = np.nonzero(filled)
        idx = np.zeros(lab.max() + 1, np.int64)
        idx[lab[filled]] = np.arange(len(ys))
        src_i = idx[lab]
        for x in bufs:
            x[~filled] = x[ys[src_i[~filled]], xs[src_i[~filled]]]
    # Bemalung saeubern: die alten 8-Bit-Kacheln haben Rauschen (Dithering) und Pixeltreppen - kantenerhaltend glaetten,
    # Farbgrenzen (Lackkanten, Streifen) bleiben scharf
    # (die Vorlage ist seit hdtex.hd_piece_clean schon sauber; hier nur noch Resampling-Flimmern daempfen)
    c8 = np.clip(col, 0, 255).astype(np.uint8)
    c8 = cv2.bilateralFilter(c8, 5, 16, 1.2)
    colf = c8.astype(np.float32)
    shade = 1.0 - AO_STR * aob ** 1.1
    rgb = colf * shade[..., None]
    rgb = rgb + (255 - rgb) * EDGE_LIGHT * ep[..., None]
    rgb = rgb * (1 - EDGE_DARK * en[..., None])
    sv = np.clip(cv2.GaussianBlur(spc, (0, 0), 0.8) * (0.40 + 0.60 * shade) + 60 * ep, 0, 255)
    out = rgb; outs = sv
    # (20.11.) Normalenkarte: feine Einzelheiten der Bemalung (Fugen, Linien, Plattenkanten, Gitter) als echte Rillen/Grate fuer das
    # Licht im Spiel - nur die Feinheiten (Hochpass), keine grossen Helligkeitsverlaeufe; WZ-Konvention "Gruen oben" (OpenGL)
    Lm = colf @ np.array([0.299, 0.587, 0.114], np.float32)
    hp = Lm - cv2.GaussianBlur(Lm, (0, 0), max(2.0, 0.9 * dens))
    hgt = cv2.GaussianBlur(np.clip(hp, -45, 45) / 45.0, (0, 0), 0.7)
    gx = cv2.Sobel(hgt, cv2.CV_32F, 1, 0, ksize=3) / 8.0; gy = cv2.Sobel(hgt, cv2.CV_32F, 0, 1, ksize=3) / 8.0
    nrm = np.stack([-gx * NM_STR, gy * NM_STR, np.ones_like(gx)], -1)
    nrm /= np.linalg.norm(nrm, axis=-1, keepdims=True)
    nmap = np.clip((nrm * 0.5 + 0.5) * 255, 0, 255).astype(np.uint8)
    page = "page-%d-mfr%03d.png" % (page_no, page_no - PAGE0)
    spage = page.replace(".png", "_sm.png")
    npage = page.replace(".png", "_nm.png")
    half = (S // 2, S // 2)
    Image.fromarray(cv2.resize(nmap, half, interpolation=cv2.INTER_AREA), "RGB").save(os.path.join(TP, npage), optimize=True)
    if has_alpha:
        rgba = np.dstack([np.clip(out, 0, 255), np.clip(alb, 0, 255)]).astype(np.uint8)
        Image.fromarray(rgba, "RGBA").save(os.path.join(TP, page), optimize=True)
    else:
        Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, page), optimize=True)
    Image.fromarray(cv2.resize(np.clip(outs, 0, 255).astype(np.uint8), half, interpolation=cv2.INTER_AREA), "L").convert("RGB").save(os.path.join(TP, spage), optimize=True)
    # neue UV je Original-Dreieck (Rueckseiten: UV der Vorderseite, je Ecke nach Lage)
    uv_by_tri = []
    for pi, pd in enumerate(pies):
        td = TD[pi]
        if td is None:
            uv_by_tri.append(None); continue
        pidx = {t: i for i, t in enumerate(td["prim"])}
        L = []
        for t in range(len(td["tris"])):
            t0 = td["twin_of"][t]
            if t0 == -2:
                L.append(None); continue
            base = t if t0 == -1 else t0
            i = pidx.get(base)
            if i is None or (pi, i) not in newuv:
                L.append(None); continue
            uvp = newuv[(pi, i)]; kb = td["K"][base]
            L.append([tuple(uvp[kb.index(kk)]) for kk in td["K"][t]])
        uv_by_tri.append(L)
    for pi, pd in enumerate(pies):
        if pd is None:
            continue
        td = TD[pi]
        head = []
        for h in pd["head"]:
            if h.startswith("TEXTURE"):
                h = "TEXTURE 0 %s 0 0" % page
            elif h.startswith("SPECULARMAP"):
                h = "SPECULARMAP 0 %s" % spage
            head.append(h)
        if not any(h.startswith("SPECULARMAP") for h in head):
            head.insert(next(i for i, h in enumerate(head) if h.startswith("TEXTURE")) + 1, "SPECULARMAP 0 %s" % spage)
        head = [h for h in head if not h.startswith("NORMALMAP")]
        # (20.11.) PIE 3 verlangt NORMALMAP VOR SPECULARMAP (sonst bricht das Laden mit "Expecting 'LEVELS' directive" ab)
        head.insert(next(i for i, h in enumerate(head) if h.startswith("SPECULARMAP")), "NORMALMAP 0 %s" % npage)
        L = [h for h in head if h.strip()]
        P = pd["lv"]["pts"]
        L += ["LEVEL 1", "POINTS %d" % len(P)] + ["\t%.3f %.3f %.3f" % tuple(p) for p in P]
        polys = []
        for t, (fl, ids, _) in enumerate(td["tris"]):
            uv = uv_by_tri[pi][t]
            if uv is None:
                continue
            polys.append("\t%s 3 %d %d %d %s" % (fl, ids[0], ids[1], ids[2], " ".join("%.6f %.6f" % q for q in uv)))
        L += ["POLYGONS %d" % len(polys)] + polys + pd["lv"]["tail"]
        open(pd["f"], "w", encoding="latin-1", newline="\n").write("\n".join(L) + "\n")
    # Beute-Teil: dieselben Dreiecke in derselben Reihenfolge (mfparts.feature_pie) -> dieselben neuen UV
    feat_ok = False
    ff = os.path.join(FD, "mfp_%s.pie" % part["id"].lower())
    if os.path.exists(ff) and all(pd is not None for pd in pies):
        fh, fl_ = parse(open(ff, encoding="latin-1").read())
        seq = [uv for L in uv_by_tri for uv in L]
        if len(fl_) == 1 and len(fl_[0]["polys"]) == len(seq) and all(len(p[1]) == 3 for p in fl_[0]["polys"]) and all(u is not None for u in seq):
            lv = fl_[0]
            Lf = []
            for h in fh:
                if h.startswith("TEXTURE"):
                    h = "TEXTURE 0 %s 0 0" % page
                elif h.startswith("SPECULARMAP"):
                    h = "SPECULARMAP 0 %s" % spage
                if h.startswith("SPECULARMAP"):
                    Lf.append("NORMALMAP 0 %s" % npage)   # (20.11.) vor SPECULARMAP (PIE 3)
                if h.strip() and not h.startswith("NORMALMAP"):
                    Lf.append(h)
            Lf += ["LEVEL 1", "POINTS %d" % len(lv["pts"])] + ["\t%.3f %.3f %.3f" % tuple(p) for p in lv["pts"]]
            Lf.append("POLYGONS %d" % len(lv["polys"]))
            for (fl, ids, _), uv in zip(lv["polys"], seq):
                Lf.append("\t%s 3 %d %d %d %s" % (fl, ids[0], ids[1], ids[2], " ".join("%.6f %.6f" % q for q in uv)))
            Lf += lv["tail"]
            open(ff, "w", encoding="latin-1", newline="\n").write("\n".join(Lf) + "\n")
            feat_ok = True
    return page, dens, S, feat_ok


def main():
    P = json.load(open(os.path.join(MD, "parts.json")))
    only = os.environ.get("MFRETEX_ONLY")
    cache_f = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cache_mfretex_ao.json")
    try:
        cache = json.load(open(cache_f))
    except Exception:
        cache = {}
    n = skipped = feats = 0; page_no = PAGE0
    for part in P["parts"]:
        if part.get("kind") not in ("torso", "leg", "arm"):
            continue
        if only and part["id"] not in only.split(","):
            continue
        r = process_part(part, page_no, cache)
        if r is None:
            skipped += 1; continue
        page_no += 1; n += 1; feats += 1 if r[3] else 0
    try:
        json.dump(cache, open(cache_f, "w"))
    except Exception:
        pass
    # alte Kachel-Seiten, auf die nichts mehr zeigt, entfernen (Paketgroesse)
    used = set()
    for d, _, fns in os.walk(OUT):
        for fn in fns:
            if fn.lower().endswith(".pie"):
                for line in open(os.path.join(d, fn), encoding="latin-1"):
                    if line.startswith("TEXTURE") or line.startswith("SPECULARMAP"):
                        used.add(line.split()[2])
                    elif line.startswith("LEVEL"):
                        break
    gone = 0
    if not only:
        for fn in os.listdir(TP):
            if "-mfp" in fn and fn.endswith(".png") and fn not in used:
                os.remove(os.path.join(TP, fn)); gone += 1
    print("MF-Combotteile neu texturiert: %d Teile (eigene UV, Verdeckung, Kanten), %d Beute-Teile mit, %d uebersprungen, Seiten %d..%d, %d alte Seiten entfernt"
          % (n, feats, skipped, PAGE0, page_no - 1, gone))


if __name__ == "__main__":
    main()
