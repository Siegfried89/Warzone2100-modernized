"""infbody.py OUT - Wunsch 21.11. 00:21: "Die Scavenger-Oberkoerper an den Oberarmen (Bizeps) und am oberen Ruecken und Schulter etwas
muskuloeser machen, ganz nach den Sprites. Dass man es gut beim nackten Oberkoerper sieht. Allerdings nicht uebertreiben, dass es zu
unrealistisch aussieht. Allgemein den Oberkoerper noch mal ueberpruefen, ob der zu lang gezogen ist, wie der Kopf ja war."

Fuer alle 3D-Scavenger (Texturseiten page-32-punk* / page-32-soldier*; NP-Soldaten, MF-Besatzung und C&C3-Infanterie tragen Panzerung
und bleiben) in allen Haltungen (Stand, Lauf, Schuss, Zielen):
 - Rumpf neu (statt des Kastens aus 40 Dreiecken): Ringe mit V-Form - Taille etwas schmaler, Brust und Latissimus breiter, Brustmuskeln,
   Trapez (die Schultern fallen zum Hals ab), Schulterblaetter, Wirbelsaeulen-Rinne; glatte Normalen. Das Becken (Hose, Guertel) bleibt,
   der neue Rumpf sitzt genau auf dessen Kante. Die Textur-Aufteilung bleibt (Ruecken | rechte Seite | Brust | linke Seite), damit
   Westen und Guertelschnalle an ihrem Platz sind.
 - Rumpf 0,5 kuerzer (Guertel-Schulter 29 % -> 26 % der Koerperhoehe; Sprite ~27 %): Kopf, Hals, Haare, Schulterpanzer, Arme und Waffe
   ruecken nach unten (Arme/Waffe: Lage je Bild um die gedrehte Strecke), danach alles um 2,6 % groesser = gleiche Gesamthoehe.
 - Oberarme neu: Deltamuskel als Kugel an der Schulter, Bizeps vorn (dorthin beugt der Ellbogen), Trizeps hinten; glatte Normalen.
 - Zielen (fireknee3d*-aim): die Oberarme hingen dort ueber den Schultern in der Luft - Schulter jetzt am Rumpf, Ellbogen neu gerechnet
   (zweigliedrig), Hand bleibt am Gewehr.
Masse und Muskel-Felder: scavbody.py (dieselben nutzt infskin.py fuer die Hautzeichnung).
Laeuft NACH infhead.py, VOR infskin.py.   infbody.py OUT"""
import sys, os, glob, re, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as ap
import scavbody as sb
from wz_scale import scale_pie

FAMILY = ("exbloke3d{}.pie", "runanim3d{}.pie", "fireknee3d{}.pie", "fireknee3d{}-aim.pie")
PAGES = ("page-32-punk", "page-32-soldier")
UPPER = {1: 2, 5: 6}                 # Oberarm -> Unterarm (0-basiert)
WEAPON = 9
# Textur-Ecken des Rumpfs in Bildpunkten der 256er Grundseite: (am Guertel, an der Brust)
FC, BC = 124.0, 36.0
FR, BR, BLB, BLS, FL = (94.0, 90.0), (65.0, 70.0), (7.0, 2.0), (178.0, 182.0), (153.0, 158.0)
BLS_TOP = 168.0                      # oberhalb der Brust (alte Hoehe ab 14,9): rechts daneben liegt die Flaeche des linken Unterarms


# ---------------------------------------------------------------- Datei <-> Ebenen
def split_levels(text):
    L = text.split("\n")
    st = [i for i, l in enumerate(L) if re.match(r"LEVEL \d+", l)]
    return L[:st[0]], [L[a:b] for a, b in zip(st, st[1:] + [len(L)])]


def parse_block(bl):
    i = next(k for k, l in enumerate(bl) if l.startswith("POINTS"))
    n = int(bl[i].split()[1])
    pts = np.array([[float(v) for v in bl[i + 1 + k].split()[:3]] for k in range(n)])
    j = i + 1 + n
    normals = None
    if bl[j].startswith("NORMALS"):
        m = int(bl[j].split()[1]); normals = bl[j + 1:j + 1 + m]; j += 1 + m
    assert bl[j].startswith("POLYGONS"), bl[j]
    m = int(bl[j].split()[1])
    return dict(pre=bl[:i], pts=pts, normals=normals, polys=bl[j + 1:j + 1 + m], rest=bl[j + 1 + m:])


def build_block(d):
    out = list(d["pre"]) + ["POINTS %d" % len(d["pts"])] + ["\t%.4f %.4f %.4f" % tuple(p) for p in d["pts"]]
    if d["normals"] is not None:
        assert len(d["normals"]) == len(d["polys"])
        out += ["NORMALS %d" % len(d["normals"])] + list(d["normals"])
    return out + ["POLYGONS %d" % len(d["polys"])] + list(d["polys"]) + list(d["rest"])


def pidx(l):
    q = l.split(); c = int(q[1])
    return [int(x) for x in q[2:2 + c]], [float(x) for x in q[2 + c:2 + 3 * c]]


def poly_line(idx, uv):
    return "\t200 3 %d %d %d " % tuple(idx) + " ".join("%.6f" % v for v in uv)


def normal_line(ns, sign=-1.0):
    """Ecken-Normalen einer Flaeche; sign -1: aus nach aussen zeigenden Normalen die Datei-Richtung (nach innen, wie cross(p3-p1, p2-p1))"""
    return "\t" + " ".join("%.4f %.4f %.4f" % tuple(sign * np.asarray(n)) for n in ns)


def components(n, polys):
    par = list(range(n))
    def f(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    for l in polys:
        idx = pidx(l)[0]
        for x in idx[1:]:
            ra, rb = f(idx[0]), f(x)
            if ra != rb: par[ra] = rb
    return np.array([f(i) for i in range(n)])


def frames_of(bl):
    """-> (Zeile der ANIMOBJECT-Angabe, [Bilder als Listen]) oder (None, [])"""
    for i, l in enumerate(bl):
        if l.startswith("ANIMOBJECT"):
            n = int(l.split()[3])
            fr = []
            for k in range(n):
                v = bl[i + 1 + k].split()
                fr.append([int(x) for x in v[:7]] + [float(x) for x in v[7:10]])
            return i, fr
    return None, []


def put_frames(bl, i, fr):
    for k, f in enumerate(fr):
        bl[i + 1 + k] = "\t%d %d %d %d %d %d %d %g %g %g" % tuple(f)


# ---------------------------------------------------------------- Flaechen aus einem Gitter (Ringe x Spalten, Spalten geschlossen)
def grid_normals(V, outward):
    """Ecken-Normalen eines Gitters (Zeilen offen, Spalten rundum), nach aussen (Vorzeichen wie outward(V))"""
    nr, nc = V.shape[:2]
    N = np.zeros_like(V)
    for i in range(nr - 1):
        for j in range(nc):
            j1 = (j + 1) % nc
            a, b, c, d = V[i, j], V[i, j1], V[i + 1, j1], V[i + 1, j]
            n = np.cross(c - a, d - b)
            for (ii, jj) in ((i, j), (i, j1), (i + 1, j1), (i + 1, j)):
                N[ii, jj] += n
    ln = np.linalg.norm(N, axis=-1, keepdims=True)
    N = N / np.maximum(ln, 1e-12)
    if (N * outward).sum() < 0:
        N = -N
    return N


def tri(P3, N3, UV3, out_dir):
    """ein Dreieck in der Umlaufrichtung dieser Modelle: die Flaechennormale der Engine, cross(p3 - p1, p2 - p1), zeigt bei allen
    Infanterie-Modellen (alte Flaechen, Koepfe aus infhead.py) nach INNEN - genauso die Normalen in der Datei (siehe normal_line)"""
    a, b, c = P3
    if np.cross(c - a, b - a) @ out_dir > 0:
        return (0, 2, 1)
    return (0, 1, 2)


# ---------------------------------------------------------------- Rumpf
def chart_of(j, j1):
    a, b = sb.PHI[j], sb.PHI[j1]
    if abs(a) == 180.0: a = math.copysign(180.0, b if b != 0 else 1)
    if abs(b) == 180.0: b = math.copysign(180.0, a if a != 0 else 1)
    m = (a + b) / 2
    if abs(m) < sb.A_FRONT: return "F"
    if abs(m) > sb.A_BACK: return "B"
    return "R" if m > 0 else "L"


def torso_uv(phi, y, chart, back_sign):
    """Bildpunkt (256er Grundseite) fuer Spalte phi, Hoehe y (neu) in der Karte chart; back_sign: Seite der Rueckenmitte-Spalte"""
    yo = float(sb.y_old(y))
    k = min(max((yo - 10.5) / (sb.Y_CHEST_OLD - 10.5), 0.0), 1.0)
    lerp = lambda p: p[0] + (p[1] - p[0]) * k
    vf = min(max(238.0 - 14.62 * (yo - 10.3594), 147.0), 255.5)
    vb = min(max(235.0 - 14.52 * (yo - 10.7061), 151.0), 250.0)
    ap_ = abs(phi)
    if chart == "F":
        s = phi / sb.A_FRONT
        u = FC - s * (FC - lerp(FR)) if s >= 0 else FC + (-s) * (lerp(FL) - FC)
        return u, vf
    if chart == "B":
        s = (ap_ - sb.A_BACK) / (180.0 - sb.A_BACK)
        sign = back_sign if ap_ == 180.0 else (1 if phi > 0 else -1)
        u = lerp(BR) + s * (BC - lerp(BR)) if sign > 0 else lerp(BLB) + s * (BC - lerp(BLB))
        return u, vb
    s = (ap_ - sb.A_FRONT) / (sb.A_BACK - sb.A_FRONT)
    bls = lerp(BLS) + (BLS_TOP - lerp(BLS)) * min(max((yo - 14.2) / 0.7, 0.0), 1.0)
    u = lerp(FR) + s * (lerp(BR) - lerp(FR)) if chart == "R" else lerp(FL) + s * (bls - lerp(FL))
    return u, (1 - s) * vf + s * vb


def build_torso(B):
    """-> Punkte (n x 3), Dreiecke [(i0, i1, i2)], Normalen je Ecke, Textur-Bildpunkte je Ecke"""
    rows = [sb.belt_points(B)] + [sb.ring_points(*r) for r in sb.RINGS]
    V = np.array(rows)
    nr, nc = V.shape[:2]
    outw = V - np.array([0.0, 0.0, sb.ZC]); outw[..., 1] = 0.3 * np.maximum(V[..., 1] - 14.0, 0)
    N = grid_normals(V, outw)
    h = sb.torso_geo(V)
    fade = np.ones(nr); fade[0] = 0.0; fade[1] = 0.55; fade[-1] = 0.0; fade[-2] = 0.5
    V = V + N * (h * fade[:, None])[..., None]
    V[..., 0] = np.where(np.abs(sb.PHI)[None, :] % 180.0 == 0, 0.0, V[..., 0])       # Mittelspalten bleiben in der Mitte
    N = grid_normals(V, outw)
    pts = V.reshape(-1, 3)
    tris, nrm, uvs = [], [], []
    for i in range(nr - 1):
        for j in range(nc):
            j1 = (j + 1) % nc
            ch = chart_of(j, j1)
            bs = 1 if (sb.PHI[j] > 0 or sb.PHI[j1] > 0) and not (sb.PHI[j] < 0 or sb.PHI[j1] < 0) else -1
            q = [(i, j), (i, j1), (i + 1, j1), (i + 1, j)]
            # Diagonale so, dass die Muskel-Formen rund bleiben (kuerzere der beiden)
            d0 = np.linalg.norm(V[q[0]] - V[q[2]]); d1 = np.linalg.norm(V[q[1]] - V[q[3]])
            pairs = ((q[0], q[1], q[2]), (q[0], q[2], q[3])) if d0 <= d1 else ((q[0], q[1], q[3]), (q[1], q[2], q[3]))
            for t3 in pairs:
                P3 = [V[c] for c in t3]
                if np.linalg.norm(np.cross(P3[1] - P3[0], P3[2] - P3[0])) < 1e-9:
                    continue
                o = tri(P3, None, None, sum(N[c] for c in t3))
                t3 = [t3[k] for k in o]
                tris.append([c[0] * nc + c[1] for c in t3])
                nrm.append([N[c] for c in t3])
                uvs.append([torso_uv(sb.PHI[c[1]], V[c][1], ch, bs) for c in t3])
    return pts, tris, nrm, uvs


def uv_fit(polys, body_polys, ref_px):
    """Massstab der Texturseite dieses Modells: u_n = a u + b, v_n = c v + d (aus den alten Rumpf-Flaechen gegen die 256er Grundseite).
    Die Westen-Seiten (page-32-soldier*) haben oben auf den Schultern eigene Flaechen-Karten - die zaehlen nicht mit."""
    U = np.array([pidx(polys[k])[1] for k in body_polys]).reshape(-1, 2)
    R = np.asarray(ref_px).reshape(-1, 2)
    out = []
    for ax in range(2):
        ok = np.ones(len(R), bool)
        for _ in range(4):
            A = np.stack([R[:, ax], np.ones(len(R))], 1)
            s = np.linalg.lstsq(A[ok], U[ok, ax], rcond=None)[0]
            err = np.abs(A @ s - U[:, ax])
            ok = err < max(np.median(err) * 4, 1.5e-3)
        if ok.sum() < 0.6 * len(R) or err[ok].max() > 2e-3:
            return None
        out.append(s)
    return out


def new_level1(d, ref):
    P, polys = d["pts"], d["polys"]
    comp = components(len(P), polys)
    body = next(c for c in np.unique(comp) if P[comp == c][:, 1].min() < 9.5)
    bp = [k for k, l in enumerate(polys) if comp[pidx(l)[0][0]] == body]
    pel = [k for k in bp if all(P[i][1] <= sb.Y_BELT for i in pidx(polys[k])[0])]
    tor = [k for k in bp if k not in pel]
    if len(bp) != 64 or len(pel) != 16:
        return None
    if ref.get("px") is None:
        ref["px"] = [[v * 256.0 for v in pidx(polys[k])[1]] for k in tor]            # Grundseite 256 x 256 (erstes Modell)
    fit = uv_fit(polys, tor, ref["px"])
    if fit is None:
        return None
    (ua, ub), (va, vb) = fit
    # Guertelkante: Kanten, die Becken und alter Rumpf gemeinsam haben (ein Sechseck)
    def edges(ks):
        out = set()
        for k in ks:
            idx = pidx(polys[k])[0]
            for a, b in ((idx[0], idx[1]), (idx[1], idx[2]), (idx[2], idx[0])):
                out.add((min(a, b), max(a, b)))
        return out
    edge = sorted({i for e in edges(pel) & edges(tor) for i in e})
    if len(edge) != 6:
        return None
    B = P[edge]
    B = B[np.argsort(-np.degrees(np.arctan2(B[:, 0], B[:, 2] - sb.ZC)) % 360.0)]
    tp, tt, tn, tuv = build_torso(B)
    # alles andere der Ebene (Hals, Kopf, Haare, Schulterpanzer) rueckt mit den Schultern nach unten
    P2 = P.copy()
    P2[comp != body, 1] -= sb.DELTA
    keep = [k for k in range(len(polys)) if k not in set(tor)]
    used = sorted({i for k in keep for i in pidx(polys[k])[0]})
    mp = {o: n for n, o in enumerate(used)}
    pts = np.vstack([P2[used], tp])
    off = len(used)
    npl, nnl = [], []
    for k in keep:
        idx, uv = pidx(polys[k])
        npl.append(poly_line([mp[i] for i in idx], uv))
        if d["normals"] is not None:
            nnl.append(d["normals"][k])
        else:
            fn = np.cross(P2[idx[2]] - P2[idx[0]], P2[idx[1]] - P2[idx[0]]); fn = fn / max(np.linalg.norm(fn), 1e-12)
            nnl.append(normal_line([fn] * 3, 1.0))
    for t3, n3, u3 in zip(tt, tn, tuv):
        npl.append(poly_line([i + off for i in t3], [w for (u, v) in u3 for w in (ua * u + ub, va * v + vb)]))
        nnl.append(normal_line(n3))
    out = dict(d); out["pts"] = pts; out["polys"] = npl; out["normals"] = nnl
    out["rest"] = conn_down(d["rest"])
    return out


def conn_down(rest):
    """Verbindungspunkt (Kopfhoehe) mit nach unten: Zeile "x z y" """
    rest = list(rest)
    for i, l in enumerate(rest):
        if l.startswith("CONNECTORS"):
            for k in range(int(l.split()[1])):
                q = rest[i + 1 + k].split()
                if float(q[2]) > sb.Y_CHEST_OLD:
                    q[2] = ("%.4f" % (float(q[2]) - sb.DELTA)).rstrip("0").rstrip(".")
                    rest[i + 1 + k] = "\t" + " ".join(q)
    return rest


# ---------------------------------------------------------------- Oberarm
def arm_rings(P):
    xs = np.abs(P[:, 0])
    S = [i for i in range(len(P)) if 2.7 < xs[i] < 3.2]
    E = [i for i in range(len(P)) if xs[i] > 5.4]
    return S, E


class TubeUV:
    """Textur-Lage des alten Arm-Schlauchs als Funktion von (Winkel, Stelle) - je alter Flaeche in ihrer eigenen Karte"""
    def __init__(self, P, polys, A0, A1, S, E):
        ring = set(S) | set(E)
        self.tris = []
        seam = {}
        for l in polys:
            idx, uv = pidx(l)
            if not all(i in ring for i in idx):
                continue
            t, psi, _ = sb.arm_param(P[idx], A0, A1)
            t = np.array([0.0 if i in S else 1.0 for i in idx])
            psi = psi.copy()
            for k in (1, 2):
                psi[k] = psi[0] + (psi[k] - psi[0] + math.pi) % (2 * math.pi) - math.pi
            self.tris.append((np.stack([psi, t], 1), np.array(uv).reshape(3, 2)))
            for k, i in enumerate(idx):
                seam.setdefault(i, set()).add((round(uv[2 * k], 4), round(uv[2 * k + 1], 4)))
        two = [i for i, s in seam.items() if len(s) > 1]
        s0 = [i for i in two if i in S]; s1 = [i for i in two if i in E]
        assert len(s0) == 1 and len(s1) == 1, (two, S, E)
        _, p0, _ = sb.arm_param(P[s0], A0, A1); _, p1, _ = sb.arm_param(P[s1], A0, A1)
        self.psi0 = float(p0[0]); self.psi1 = self.psi0 + (float(p1[0]) - self.psi0 + math.pi) % (2 * math.pi) - math.pi

    def seam(self, tc):
        return self.psi0 + (self.psi1 - self.psi0) * tc

    def at(self, psi, tc):
        best = None
        for Q, UV in self.tris:
            for sh in (-2 * math.pi, 0.0, 2 * math.pi):
                p = np.array([psi + sh, tc])
                M = np.array([[Q[0, 0] - Q[2, 0], Q[1, 0] - Q[2, 0]], [Q[0, 1] - Q[2, 1], Q[1, 1] - Q[2, 1]]])
                if abs(np.linalg.det(M)) < 1e-12: continue
                w01 = np.linalg.solve(M, p - Q[2]); w = np.array([w01[0], w01[1], 1 - w01.sum()])
                m = w.min()
                if best is None or m > best[0]:
                    best = (m, w @ UV)
                if m >= -1e-9:
                    return w @ UV
        return best[1]


def build_arm(d):
    P, polys = d["pts"], d["polys"]
    S, E = arm_rings(P)
    if len(P) != 12 or len(S) != 4 or len(E) != 4:
        return None
    A0, A1 = P[S].mean(0), P[E].mean(0)
    e, u, f, L = sb.arm_frame(A0, A1)
    tu = TubeUV(P, polys, A0, A1, S, E)
    T, SEG = sb.ARM_T, sb.ARM_SEG
    T0, T1 = T[0], T[-1]
    tc = np.clip((T - T0) / (T1 - T0), 0, 1)
    V = np.zeros((len(T), SEG, 3)); PS = np.zeros((len(T), SEG))
    for i, t in enumerate(T):
        for k in range(SEG):
            psi = tu.seam(tc[i]) + 2 * math.pi * k / SEG
            PS[i, k] = psi
            V[i, k] = A0 + e * (L * t) + sb.arm_radius(t, psi) * (math.cos(psi) * u + math.sin(psi) * f)
    cen = np.array([A0 + e * (L * t) for t in T])
    N = grid_normals(V, V - cen[:, None, :])
    pts = [p for p in V.reshape(-1, 3)]
    tris, nrm, uvs = [], [], []
    for i in range(len(T) - 1):
        for k in range(SEG):
            k1 = (k + 1) % SEG
            q = [(i, k), (i, k1), (i + 1, k1), (i + 1, k)]
            for t3 in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
                P3 = [V[c] for c in t3]
                o = tri(P3, None, None, sum(N[c] for c in t3))
                t3 = [t3[m] for m in o]
                tris.append([c[0] * SEG + c[1] for c in t3])
                nrm.append([N[c] for c in t3])
                uv3 = []
                for c in t3:
                    kk = c[1] if not (c[1] == 0 and k1 == 0) else SEG       # letzte Spalte: die Naht von der anderen Seite
                    mid = k + 0.5
                    psi = tu.seam(tc[c[0]]) + 2 * math.pi * (kk + 1e-4 * (1 if mid > kk else -1)) / SEG
                    uv3.append(tu.at(psi, tc[c[0]]))
                uvs.append(uv3)
    # Enden schliessen (innen im Rumpf / im Unterarm)
    for end, row, tt, sgn in ((0, 0, T0 - 0.05, -1.0), (1, len(T) - 1, T1 + 0.03, 1.0)):
        c0 = A0 + e * (L * tt)
        ci = len(pts); pts.append(c0)
        for k in range(SEG):
            k1 = (k + 1) % SEG
            P3 = [c0, V[row, k], V[row, k1]]
            o = tri(P3, None, None, e * sgn)
            ids = [ci, row * SEG + k, row * SEG + k1]; ns = [e * sgn, N[row, k], N[row, k1]]
            uu = [tu.at(tu.seam(tc[row]) + 2 * math.pi * (k + 0.5) / SEG, tc[row])] * 3
            tris.append([ids[m] for m in o]); nrm.append([ns[m] for m in o]); uvs.append(uu)
    out = dict(d)
    out["pts"] = np.array(pts)
    out["polys"] = [poly_line(t3, [w for uv in u3 for w in uv]) for t3, u3 in zip(tris, uvs)]
    out["normals"] = [normal_line(n3) for n3 in nrm]
    return out


def smooth_level(d):
    """Unterarm: die alte kantige Form bleibt, bekommt aber weiche Normalen (Mittel der Flaechen je Punkt) - passt zum runden Oberarm"""
    P, polys = d["pts"], d["polys"]
    idx = [pidx(l)[0] for l in polys]
    F = [np.cross(P[i[2]] - P[i[0]], P[i[1]] - P[i[0]]) for i in idx]          # Richtung wie die Engine (nach innen), flaechengewichtet
    acc = {}
    for i3, f in zip(idx, F):
        for v in i3:
            k = tuple(np.round(P[v], 3)); acc[k] = acc.get(k, 0) + f
    out = dict(d)
    nl = []
    for i3, f in zip(idx, F):
        fn = f / max(np.linalg.norm(f), 1e-12)
        ns = []
        for v in i3:
            n = acc[tuple(np.round(P[v], 3))]; n = n / max(np.linalg.norm(n), 1e-12)
            ns.append(n if n @ fn > 0.2 else fn)
        nl.append(normal_line(ns, 1.0))
    out["normals"] = nl
    return out


# ---------------------------------------------------------------- Bilder: Schultern tiefer, Zielen neu
def fm(fr):
    return ap.frame_matrix(tuple(fr))


def shift_frames(blocks):
    """Arme und Waffe folgen den tieferen Schultern: Lage je Bild um R(Rumpf) * (0, -DELTA, 0)"""
    i0, f0 = frames_of(blocks[0])
    if i0 is None: return
    for li in (1, 2, 5, 6, WEAPON):
        if li >= len(blocks): continue
        ii, fr = frames_of(blocks[li])
        if ii is None or len(fr) != len(f0): continue
        for k in range(len(fr)):
            v = fm(f0[k])[:3, :3] @ np.array([0.0, -sb.DELTA, 0.0])
            fr[k][1] += int(round(v[0] * 1000)); fr[k][2] += int(round(v[2] * 1000)); fr[k][3] += int(round(v[1] * 1000))
        put_frames(blocks[li], ii, fr)
    # Muendungsfeuer (Ebene ohne Bilder, steht fest am Gewehr): mit nach unten
    v = fm(f0[0])[:3, :3] @ np.array([0.0, -sb.DELTA, 0.0])
    for li in range(WEAPON + 1, len(blocks)):
        if frames_of(blocks[li])[0] is not None: continue
        d = parse_block(blocks[li]); d["pts"] = d["pts"] + v
        blocks[li][:] = build_block(d)


def swing(a, b):
    """kleinste Drehung, die die Richtung a auf b legt"""
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); s = np.linalg.norm(v); c = float(a @ b)
    if s < 1e-9:
        return np.eye(3)
    k = v / s
    Kx = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + s * Kx + (1 - c) * (Kx @ Kx)


def arm_points(blocks):
    """Schulter-/Ellbogen-Mitte des Oberarms, Ellbogen-Ende und Hand des Unterarms (alte Punkte, Grundstellung)"""
    out = {}
    for up, fo in UPPER.items():
        Pu = parse_block(blocks[up])["pts"]; Pf = parse_block(blocks[fo])["pts"]
        S, E = arm_rings(Pu)
        xf = np.abs(Pf[:, 0])
        out[up] = (Pu[S].mean(0), Pu[E].mean(0), Pf[xf < xf.min() + 0.6].mean(0), Pf[xf > xf.max() - 1.0].mean(0))
    return out


def fix_aim(blocks, AP, rest):
    """Zielen: Schulter an den Rumpf (Lage wie in der Ruhestellung der Schuss-Animation 'rest': Oberarm-Schulter im Rumpf-Raum),
    Hand bleibt am Gewehr, Ellbogen zweigliedrig neu"""
    i0, f0 = frames_of(blocks[0])
    for up, fo in UPPER.items():
        A0, A1, F0, HN = AP[up]
        a = float(np.linalg.norm(A1 - A0)); b = float(np.linalg.norm(HN - F0))
        iu, fu = frames_of(blocks[up]); jf, ff = frames_of(blocks[fo])
        for k in range(len(fu)):
            M1, Mu, Mf = fm(f0[k]), fm(fu[k]), fm(ff[k])
            S = M1[:3, :3] @ rest[up] + M1[:3, 3]
            H = Mf[:3, :3] @ HN + Mf[:3, 3]
            Eo = Mf[:3, :3] @ F0 + Mf[:3, 3]
            dv = H - S; dist = float(np.linalg.norm(dv))
            if dist > 0.985 * (a + b):                     # ausser Reichweite: Schulter ein Stueck mit nach vorn
                S = S + dv / dist * (dist - 0.985 * (a + b)); dv = H - S; dist = float(np.linalg.norm(dv))
            n = dv / dist
            x = (a * a - b * b + dist * dist) / (2 * dist)
            hgt = math.sqrt(max(a * a - x * x, 0.0))
            w = (Eo - S) - ((Eo - S) @ n) * n
            if np.linalg.norm(w) < 1e-6:
                w = np.array([0.0, -1.0, 0.0]) - (-n[1]) * n
            w = w / np.linalg.norm(w)
            El = S + n * x + w * hgt
            Ru = swing(Mu[:3, :3] @ (A1 - A0), El - S) @ Mu[:3, :3]
            Mu2 = np.eye(4); Mu2[:3, :3] = Ru; Mu2[:3, 3] = S - Ru @ A0
            Rf = swing(Mf[:3, :3] @ (HN - F0), H - El) @ Mf[:3, :3]
            Mf2 = np.eye(4); Mf2[:3, :3] = Rf; Mf2[:3, 3] = El - Rf @ F0
            fu[k] = list(ap.matrix_to_frame(Mu2, fu[k][0], tuple(fu[k][7:10])))
            ff[k] = list(ap.matrix_to_frame(Mf2, ff[k][0], tuple(ff[k][7:10])))
        put_frames(blocks[up], iu, fu); put_frames(blocks[fo], jf, ff)


def rest_shoulders(blocks, AP):
    """Oberarm-Schulter im Rumpf-Raum, Bild 0"""
    i0, f0 = frames_of(blocks[0])
    out = {}
    for up in UPPER:
        iu, fu = frames_of(blocks[up])
        X = np.linalg.inv(fm(f0[0])) @ fm(fu[0])
        out[up] = X[:3, :3] @ AP[up][0] + X[:3, 3]
    return out


def main(OUT):
    BD = os.path.join(OUT, "components", "bodies")
    ref = {}
    stands = sorted(glob.glob(os.path.join(BD, "exbloke3d*.pie")), key=lambda p: (os.path.basename(p) != "exbloke3d.pie", p))
    nm = nf = 0
    for stand in stands:
        suf = os.path.basename(stand)[len("exbloke3d"):-4]
        if suf.endswith("-aim"):
            continue
        t = open(stand, encoding="latin-1").read()
        page = re.search(r"^TEXTURE \d+ (\S+)", t, re.M).group(1)
        if not page.startswith(PAGES):
            continue
        head, blocks = split_levels(t)
        l1 = new_level1(parse_block(blocks[0]), ref)
        arms = {li: build_arm(parse_block(blocks[li])) for li in UPPER}
        if l1 is None or any(a is None for a in arms.values()):
            print("  uebersprungen (anderer Aufbau):", os.path.basename(stand)); continue
        AP = arm_points(blocks)
        rest = None
        nm += 1
        for pat in FAMILY:
            path = os.path.join(BD, pat.format(suf))
            if not os.path.exists(path):
                continue
            tx = open(path, encoding="latin-1").read()
            hd, bl = split_levels(tx)
            d1 = parse_block(bl[0])
            if d1["pts"].shape != parse_block(blocks[0])["pts"].shape or len(parse_block(bl[1])["pts"]) != 12:
                print("  uebersprungen (andere Punkte):", os.path.basename(path)); continue
            shift_frames(bl)
            if pat.startswith("fireknee3d{}.pie"):
                rest = rest_shoulders(bl, AP)
            if pat.endswith("-aim.pie") and rest is not None:
                fix_aim(bl, AP, rest)
            n1 = dict(pre=d1["pre"], pts=l1["pts"], normals=l1["normals"], polys=l1["polys"], rest=conn_down(d1["rest"]))
            bl[0] = build_block(n1)
            for li, a in arms.items():
                dl = parse_block(bl[li]); na = dict(a); na["pre"] = dl["pre"]; na["rest"] = dl["rest"]
                bl[li] = build_block(na)
                fo = UPPER[li]
                df = parse_block(bl[fo])
                if df["normals"] is None:
                    bl[fo] = build_block(smooth_level(df))
            out = "\n".join(hd + [l for b in bl for l in b])
            out = scale_pie(out, sb.K)
            open(path, "w", encoding="latin-1", newline="").write(out)
            nf += 1
    print("Scavenger-Oberkoerper muskuloeser (Rumpf in V-Form, Brust, Ruecken, Schultern, Bizeps; Rumpf %.1f kuerzer): %d Modelle, %d Dateien" % (sb.DELTA, nm, nf))


if __name__ == "__main__":
    main(sys.argv[1])
