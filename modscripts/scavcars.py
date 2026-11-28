"""scavcars.py OUT [PREVIEW.png] - (Wunsch 22.11. 22:54 / 23:41) neue Scavenger-Fahrzeuge aus den Vanilla-Kartenfahrzeugen (Merkmale):
 - Nr. 1 roter Pickup (mipickup, aufrecht, (27.11.) 1,65-fach - vorher Jeep-Groesse): auf der Ladeflaeche das Scav-MG vom Turm (bbaamuzzle.pie) mit Schuetze -
   der Rodin-Low-Poly-Scav in Ziel-Haltung, normale Infanteriegroesse (scavcar_gunner.pie), Werte des Nest-MG.
 - Nr. 3 blauer PKW (miblucar, aufrecht), Nr. 2 grauer Chevy (michevy, lag auf der Seite -> aufgerichtet), Nr. 5 blauer Suzuki-Jeep
   (mijeep, lag auf der Seite und war geknickt -> aufgerichtet, Knick ausgeglichen, eingedrueckte Seite auf volle Breite):
   "normales MG wie der Trike" - der Schuetze steht in der Dachluke, Werte des Trike-MG.
 - Nr. 4 blauer Camper-Van (micamper, lag auf der Seite): aufgerichtet und auf das Van-Niveau des fahrbaren Vanilla-Campers gebracht
   (Laenge 91, Breite 33, Hoehe 35); Schuetze in der Dachluke, Trike-MG.
 Ruempfe B2ScavPickup / B2ScavChevy / B2ScavBlueCar / B2ScavSuzuki / B2ScavVan (Klasse Babas, wie der Jeep, Raeder im Modell, Laufwerk
 BaBaProp), Vorlagen ScavPickupMG / ScavChevyMG / ScavBlueCarMG / ScavSuzukiMG / ScavVanMG; fuer die Scavengers ab Spielbeginn baubar.
NACH bbaagunner.py und modsetup.py.   scavcars.py OUT"""
import sys, os, json, copy
import numpy as np

OUT = sys.argv[1]
PREV = sys.argv[2] if len(sys.argv) > 2 else None
ST = os.path.join(OUT, "stats")
CB = os.path.join(OUT, "components", "bodies"); CW = os.path.join(OUT, "components", "weapons")
BF = [os.path.join(OUT, "features"), "/tmp/claude-0/cmp/base/features"]
os.makedirs(CB, exist_ok=True)


def R(axis, a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return {"x": np.array([[1, 0, 0], [0, c, -s], [0, s, c]]), "y": np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]),
            "z": np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])}[axis]


def find_feat(name):
    for d in BF:
        if os.path.isdir(d):
            for f in os.listdir(d):
                if f.lower() == name.lower(): return os.path.join(d, f)
    raise SystemExit("Modell fehlt: " + name)


def load(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = int(L[0].split()[1]); tw = th = 256.0; page = None
    for l in L:
        p = l.split()
        if p and p[0] == "TEXTURE":
            page = p[2]
            if len(p) >= 5 and float(p[3]) > 0: tw, th = float(p[3]), float(p[4])
    i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
    P = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)])
    j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
    tris = []
    for k in range(m):
        p = L[j + 1 + k].split(); fl = int(p[0], 16); nv = int(p[1]); idx = list(map(int, p[2:2 + nv])); rest = p[2 + nv:]
        if fl & 0x4000: rest = rest[4:]
        uv = [(float(rest[2 * q]), float(rest[2 * q + 1])) for q in range(nv)]
        if ver == 2: uv = [(u / tw, v / th) for u, v in uv]
        for q in range(1, nv - 1): tris.append((idx[0], idx[q], idx[q + 1], uv[0], uv[q], uv[q + 1]))
    return P, tris, page


def save(path, P, tris, page, conns=()):
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    o += ["\t%.3f %.3f %.3f" % tuple(p) for p in P]
    o.append("POLYGONS %d" % len(tris))
    for (a, b, c, ua, ub, uc) in tris:
        o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    if conns:
        o.append("CONNECTORS %d" % len(conns)); o += ["\t%d %d %d" % tuple(int(round(v)) for v in c) for c in conns]
    open(path, "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")


def snap(Q, tris):
    """geraderuecken (Wunsch 23.11. 00:16 "das sollte doch alles komplett geradegerueckt werden"): die Kartenautos liegen schief und verdreht
    (der Camper z. B. um 20 Grad gedreht und 15 Grad gekippt). 1) Der Boden (die grosse Unterseite) wird genau waagerecht gedreht,
    2) die senkrechten Flaechen (Seiten, Front, Heck) genau auf die x/z-Achsen. Schraege Flaechen (Scheiben, Haube) zaehlen nicht."""
    def faces(Q):
        for (a, b, c, *_r) in tris:
            n = np.cross(Q[b] - Q[a], Q[c] - Q[a]); ar = np.linalg.norm(n)
            if ar > 1e-9: yield n / ar, ar
    for it in range(3):
        nb = sum((ar * u for u, ar in faces(Q) if u[1] < -0.85), np.zeros(3))
        if np.linalg.norm(nb) < 1e-6: nb = -sum((ar * u for u, ar in faces(Q) if u[1] > 0.85), np.zeros(3))
        if np.linalg.norm(nb) > 1e-6:
            nb /= np.linalg.norm(nb); t = np.array([0.0, -1.0, 0.0])
            ax = np.cross(nb, t); sn = np.linalg.norm(ax); cs = float(np.dot(nb, t))
            if sn > 1e-9:
                k = ax / sn; K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
                Rm = np.eye(3) + sn * K + (1 - cs) * (K @ K)
                Q = Q @ Rm.T
        sx = cx = 0.0
        for u, ar in faces(Q):
            if abs(u[1]) < 0.35:
                a4 = 4.0 * np.arctan2(u[0], u[2]); sx += ar * np.sin(a4); cx += ar * np.cos(a4)
        yaw = np.degrees(np.arctan2(sx, cx) / 4.0)
        Q = Q @ R("y", -yaw).T
    return Q


def orient(P, rots, flip=False, scale=(1.0, 1.0, 1.0), tris=None):
    Q = P.copy()
    for ax, a in rots: Q = Q @ R(ax, a).T
    if tris is not None: Q = snap(Q, tris)
    ext = Q.max(0) - Q.min(0)
    if ext[0] > ext[2]: Q = Q @ R("y", 90).T          # Laenge entlang z
    if flip: Q = Q @ R("y", 180).T                     # vorn = -z (wie alle WZ-Ruempfe)
    c = (Q.max(0) + Q.min(0)) / 2
    Q[:, 0] -= c[0]; Q[:, 2] -= c[2]; Q[:, 1] -= Q[:, 1].min()
    return Q * np.array(scale)


def straight_jeep(tris, L=49.0, W=24.0, HS=0.59):
    """Suzuki-Gelaendewagen (mijeep.pie) - das Wrack ist geknickt, eine Seite eingedrueckt und es liegt verdreht auf der Seite. Statt die
    Beulen zurechtzubiegen wird jede der 24 Ecken an ihren heilen Platz gesetzt. Den verraten die Texturkoordinaten: die Seitentextur
    (Raeder unten, Fenster oben) ist eine gerade Seitenansicht des heilen Autos, also gibt sie fuer jede Ecke Laenge und Hoehe; Boden,
    Dach, Motorhaube und Heck sagen, ob die Ecke links oder rechts liegt. Dach gerade bis ans Heck (Heck senkrecht wie beim echten
    Suzuki, kleine Stufe fuers Ersatzrad), Dach oben etwas schmaler; die Seitentextur wird danach genau auf die neue Seite gelegt.
    Vorn = -z. Gibt (Punkte, Dreiecke) zurueck."""
    side = {}; lr = {}; inner = set()
    for (a, b, c, ua, ub, uc) in tris:
        stufe = 0.4474 <= (ua[0] + ub[0] + uc[0]) / 3.0 < 0.4591                 # Flaeche der Heckstufe
        for v, (u, w) in ((a, ua), (b, ub), (c, uc)):
            if 0.5626 <= u < 0.6405: side[v] = ((u - 0.5645) * 1024.0, (w - 0.9473) * 1024.0)   # Seitenansicht: Laenge, Hoehe (Texel)
            elif u < 0.5626 or 0.6405 <= u < 0.679: lr[v] = 1.0 if w > 0.969 else -1.0           # Boden/Dach/Haube/Front: Seite
            if stufe and abs(u - 0.459) < 1e-3: inner.add(v)                                       # Heckstufe innen
    n = max(side) + 1
    Q = np.zeros((n, 3)); tex = {}
    for v in range(n):
        ln, h = side[v]
        if h > 35: h = 44.0; ln = 43.0 if ln > 32 else 6.0           # Dach: gerade, vorn ueber der Windschutzscheibe / hinten ueber dem Heck
        if v in inner: ln = 6.0                                      # Heckstufe
        tex[v] = (ln, h)
        x = 0.5 * W - (1.5 if h > 35 else 0.0)
        # Laenge: Heck (0) -> +z, Front (76) -> -z; rechte Seite des Wracks -> -x (180 Grad gedreht, Umlaufsinn bleibt)
        Q[v] = (-lr[v] * x, h * HS, L / 2.0 - ln * L / 76.0)
    Q[:, 1] -= Q[:, 1].min()
    out = []
    for (a, b, c, ua, ub, uc) in tris:
        if 0.5626 <= (ua[0] + ub[0] + uc[0]) / 3.0 < 0.6405:                    # Seitenflaeche: Textur genau als Seitenansicht
            ua, ub, uc = ((0.5645 + tex[q][0] / 1024.0, 0.9473 + tex[q][1] / 1024.0) for q in (a, b, c))
        out.append((a, b, c, ua, ub, uc))
    return Q, out


def mirror_side_uv(Q, tris, good=1.0):
    """die Seite, auf der das Wrack lag, hatte eine schlampige Textur (verrutscht, auf dem Kopf): sie bekommt die Seitentextur der heilen
    Seite (an derselben Laenge/Hoehe), nur die senkrechten Seitenflaechen."""
    A, Bm = [], []
    for (a, b, c, ua, ub, uc) in tris:
        n = np.cross(Q[b] - Q[a], Q[c] - Q[a]); n /= np.linalg.norm(n) + 1e-9
        if n[0] * good > 0.97:
            for q, uv in ((a, ua), (b, ub), (c, uc)): A.append((Q[q, 2], Q[q, 1], 1.0)); Bm.append(uv)
    X = np.linalg.lstsq(np.array(A), np.array(Bm), rcond=None)[0]
    out = []
    for (a, b, c, ua, ub, uc) in tris:
        n = np.cross(Q[b] - Q[a], Q[c] - Q[a]); n /= np.linalg.norm(n) + 1e-9
        if n[0] * good < -0.97:
            ua, ub, uc = (tuple(np.array((Q[q, 2], Q[q, 1], 1.0)) @ X) for q in (a, b, c))
        out.append((a, b, c, ua, ub, uc))
    return out


# ---------------------------------------------------------------- Schuetze mit MG
# (Wunsch 23.11. 00:16 "nimmt es das falsche Modell - bitte die Rodin-Low-Poly-Modelle dafuer benutzen"): der Schuetze ist der Rodin-Scav
# (Low-Poly, wie die Scav-Infanterie im Spiel) in der Ziel-Haltung aus fireknee3d-aim.pie (Bild 8 fest eingebacken, ohne Gewehr und
# Muendungsfeuer), in normaler Infanteriegroesse. Er steht hinter dem Scav-MG (bbaamuzzle.pie) und haelt es am Griff; ein duenner Pfosten traegt das MG.
import math
def parse_levels(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    levels, cur = [], None
    for l in L:
        if l.startswith("LEVEL "): cur = [l]; levels.append(cur)
        elif cur is not None: cur.append(l)
    out = []
    for lv in levels:
        pts, pol, anim = [], [], []
        k = 0
        while k < len(lv):
            t = lv[k].split()
            if t and t[0] == "POINTS":
                nn = int(t[1]); pts = [list(map(float, lv[k + 1 + q].split()[:3])) for q in range(nn)]; k += nn
            elif t and t[0] == "POLYGONS":
                nn = int(t[1]); pol = [lv[k + 1 + q].split() for q in range(nn)]; k += nn
            elif t and t[0] == "ANIMOBJECT":
                nf = int(t[3]); anim = [list(map(float, lv[k + 1 + q].split())) for q in range(nf)]; k += nf
            k += 1
        out.append((np.array(pts), pol, anim))
    page = next(l.split()[2] for l in L if l.startswith("TEXTURE"))
    return out, page

def bake(pts, anim, frame):
    """Ebenen-Animation wie die Engine (levelAnimMatrix): Verschiebung, Drehung um x/y/z, Massstab"""
    if not anim: return pts
    _, px, py, pz, rx, ry, rz, sx, sy, sz = anim[min(frame, len(anim) - 1)]
    pos = np.array([px, pz, py]) / 1000.0
    pitch, direc, roll = (math.radians(-v / 1000.0) for v in (rx, rz, ry))
    M = R("x", math.degrees(pitch)) @ R("y", math.degrees(direc)) @ R("z", math.degrees(roll)) @ np.diag([sx, sy, sz])
    return pts @ M.T + pos

FEET = 24.0                      # Standflaeche des Schuetzen ueber dem Halterungs-Nullpunkt
AIM = os.path.join(CB, "fireknee3d-aim_lp.pie")   # (23.11.) die Low-Poly-Fassung (rodinscav.py --lp) - vorher wurde versehentlich das High-Poly-Modell eingebacken
if not os.path.exists(AIM): AIM = os.path.join(CB, "fireknee3d-aim.pie")
alv, gpage = parse_levels(AIM)
gpts, gpol = [], []
hand = []
rifle_uv = None
for li, (pts, pol, anim) in enumerate(alv):
    if len(pts) == 0: continue
    if len(pts) > 200 and li > 0:            # Gewehr (Ebene 10)
        if pol: c = int(pol[0][1]); rifle_uv = pol[0][2 + c:4 + c]
        continue
    q = bake(pts, anim, 8)
    if q[:, 2].min() < -9.5 and len(pts) < 40: continue   # Muendungsfeuer vor dem Gewehr (Ebene 13)
    if li in (2, 6): hand.append(q[q[:, 1].argmax()] if False else q.mean(0))           # Unterarme -> Haende
    base = len(gpts); gpts += list(q)
    for p in pol:
        c = int(p[1]); gpol.append(p[:2] + [str(base + int(v)) for v in p[2:2 + c]] + p[2 + c:])
gpts = np.array(gpts)
hand = np.mean(hand, axis=0) if hand else np.array([0.0, 23.0, -5.0])
HAND_Z = 0.6                     # Haende am hinteren Griff des MG (wie beim Scav-MG-Turm)
shift = np.array([-hand[0], FEET, HAND_Z - hand[2]])
gpts = gpts + shift
MG_Y = FEET + hand[1] - 7.5      # MG-Drehpunkt: die Haende liegen hinten oben am MG (Oberkante = Waffen-Nullpunkt + 8), der Kopf schaut darueber
# Pfosten (unter dem MG, von den Fuessen bis knapp unter das MG), Farbe = Metall des Gewehrs
uvp = rifle_uv if rifle_uv else ["0.5", "0.5"]
pb = len(gpts)
post = [(-0.6, FEET, -0.6), (0.6, FEET, -0.6), (0.6, FEET, 0.6), (-0.6, FEET, 0.6), (-0.6, MG_Y - 0.5, -0.6), (0.6, MG_Y - 0.5, -0.6), (0.6, MG_Y - 0.5, 0.6), (-0.6, MG_Y - 0.5, 0.6)]
gpts = np.vstack([gpts, np.array(post)])
for (a_, b_, c_, d_) in ((0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
    for tri in ((a_, b_, c_), (a_, c_, d_), (a_, c_, b_), (a_, d_, c_)):
        gpol.append(["200", "3"] + [str(pb + t) for t in tri] + uvp * 3)
gl = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % gpage, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(gpts)]
gl += ["\t%.4f %.4f %.4f" % tuple(q) for q in gpts]
gl.append("POLYGONS %d" % len(gpol))
gl += ["\t" + " ".join(p) for p in gpol]
gl += ["CONNECTORS 1", "\t0 0 %d" % round(MG_Y), ""]
open(os.path.join(CW, "scavcar_gunner.pie"), "w", encoding="latin-1", newline="").write("\n".join(gl))

# ---------------------------------------------------------------- Fenster-MGs des Vans
# (Wunsch 23.11. 00:16 "aus den Fenstern kleine MGs herausgucken lassen, die herausschiessen - sehr klein, nur 1 auf jeder Seite, aber
# nicht symmetrisch"): je ein winziger MG-Lauf mit Verschlussstueck steckt in einem Seitenfenster - rechts im vorderen Fenster, schraeg
# nach vorn, links im hinteren Fenster, schraeg nach hinten (und etwas hoeher). Die Laeufe sind Teil des Van-Modells (wie beim Vanilla-
# Trike), die Waffe BabaVanMG hat kein eigenes Modell; an den Laufmuendungen sitzen die beiden Waffenpunkte (Muendungsfeuer, Geschosse).
GREY_UV = ((614 + 3) / 1024.0, (284 + 3) / 1024.0)     # gleichmaessiges, deckendes Metallgrau auf page-29-features-arizona


def ray_x(Q, tris, y, z, sign):
    """aeusserste Stelle der Van-Seite (x) auf Hoehe y, Laenge z"""
    best = 0.0
    o = np.array([0.0, y, z]); d = np.array([sign, 0.0, 0.0])
    for (a, b, c, *_r) in tris:
        A, B_, C = Q[a], Q[b], Q[c]
        e1, e2 = B_ - A, C - A; pv = np.cross(d, e2); det = np.dot(e1, pv)
        if abs(det) < 1e-9: continue
        tv = o - A; u = np.dot(tv, pv) / det
        if u < 0 or u > 1: continue
        qv = np.cross(tv, e1); v = np.dot(d, qv) / det
        if v < 0 or u + v > 1: continue
        t = np.dot(e2, qv) / det
        if t > best: best = t
    return sign * best


def roof_y(Q, tris, x, z):
    """Dachhoehe an (x, z): Strahl von oben nach unten"""
    best = None
    o = np.array([x, Q[:, 1].max() + 10.0, z]); d = np.array([0.0, -1.0, 0.0])
    for (a, b, c, *_r) in tris:
        A, B_, C = Q[a], Q[b], Q[c]
        e1, e2 = B_ - A, C - A; pv = np.cross(d, e2); det = np.dot(e1, pv)
        if abs(det) < 1e-9: continue
        tv = o - A; u = np.dot(tv, pv) / det
        if u < 0 or u > 1: continue
        qv = np.cross(tv, e1); v = np.dot(d, qv) / det
        if v < 0 or u + v > 1: continue
        t = np.dot(e2, qv) / det
        if t > 0 and (best is None or t < best): best = t
    return o[1] - best if best is not None else Q[:, 1].max()


def roof_hatch(Q, tris, x, z, size, uv):
    """(Wunsch 23.11. 00:46) schwarzes Quadrat als Dachluke unter dem Schuetzen - eigene flache Flaeche knapp ueber dem Dach, die
    Haupttextur bleibt unveraendert"""
    y = roof_y(Q, tris, x, z) + 0.15
    h = size / 2.0; base = len(Q)
    Q = np.vstack([Q, np.array([(x - h, y, z - h), (x + h, y, z - h), (x + h, y, z + h), (x - h, y, z + h)])])
    tris = list(tris)
    for tri in ((0, 2, 1), (0, 3, 2)):                                # Oberseite nach oben (Normale +y)
        A, B_, C = (Q[base + t] for t in tri)
        if np.cross(B_ - A, C - A)[1] < 0: tri = (tri[0], tri[2], tri[1])
        tris.append((base + tri[0], base + tri[1], base + tri[2], uv, uv, uv))
    return Q, tris


def add_box(Q, tris, c, d, ln, wd, ht, uv):
    """Quader (Mitte c, Laengsrichtung d) an die Punkte/Dreiecke haengen, Flaechen nach aussen"""
    d = d / np.linalg.norm(d); s_ = np.cross(d, [0.0, 1.0, 0.0]); s_ /= np.linalg.norm(s_); up = np.cross(s_, d)
    base = len(Q); pts = []
    for i in (-1, 1):
        for j in (-1, 1):
            for k in (-1, 1):
                pts.append(c + d * ln / 2 * i + s_ * wd / 2 * j + up * ht / 2 * k)
    Q = np.vstack([Q, np.array(pts)])
    quads = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3))
    for qd in quads:
        for tri in ((qd[0], qd[1], qd[2]), (qd[0], qd[2], qd[3])):
            A, B_, C = (Q[base + t] for t in tri)
            if np.dot(np.cross(B_ - A, C - A), (A + B_ + C) / 3 - c) < 0: tri = (tri[0], tri[2], tri[1])
            tris.append((base + tri[0], base + tri[1], base + tri[2], uv, uv, uv))
    return Q


def window_mgs(Q, tris):
    """zwei Fenster-MGs anbauen; gibt (Punkte, Dreiecke, [Muendung rechts, Muendung links]) zurueck"""
    tris = list(tris); tips = []
    zl = Q[:, 2].min(); L_ = Q[:, 2].max() - zl
    for sign, zf, y, yaw in ((1.0, 0.245, 28.5, 12.0), (-1.0, 0.805, 29.8, -15.0)):   # rechts vorderes Fenster / links hinteres
        z = zl + zf * L_
        xs = ray_x(Q, tris, y, z, sign)
        d = np.array([sign * np.cos(np.radians(yaw)), -0.08, -np.sin(np.radians(yaw))])
        d /= np.linalg.norm(d)
        root = np.array([xs, y, z])
        Q = add_box(Q, tris, root + d * 0.4, d, 3.6, 2.6, 2.3, GREY_UV)        # Verschlussstueck im Fensterrahmen
        Q = add_box(Q, tris, root + d * 4.4, d, 6.6, 1.4, 1.4, GREY_UV)        # Lauf
        tips.append(root + d * 7.7)
    return Q, tris, tips


# ---------------------------------------------------------------- Fahrzeuge
CARS = [
    # id, Merkmal-Modell, Drehungen, umdrehen, Massstab, Name, Waffe, Schuetze auf Ladeflaeche?
    # (Wunsch 27.11. "Den roten Pickup truck groesser machen"): Kartenauto-Groesse (Laenge 47, Hoehe 19) war neben dem Schuetzen in
    # Infanteriegroesse (28) viel zu klein - ein Pickup ist etwa 2,8-mal so lang wie ein Mensch gross: jetzt rund 78 x 31 x 40
    ("B2ScavPickup", "mipickup.pie", [], False, (1.65, 1.65, 1.65), "Scav Pickup", "BabaPickupMG", True),
    ("B2ScavChevy", "michevy.pie", [("x", -90)], True, (1.0, 1.0, 1.0), "Scav Station Wagon", "BabaCarMG", False),
    ("B2ScavBlueCar", "miblucar.pie", [], False, (1.0, 1.0, 1.0), "Scav Sedan", "BabaCarMG", False),
    ("B2ScavSuzuki", "mijeep.pie", [("z", 90)], False, (1.0, 1.0, 1.0), "Scav Offroader", "BabaCarMG", False),
    ("B2ScavVan", "micamper.pie", [("z", 90)], False, None, "Scav Van", "BabaCarMG", False),
]
VAN = (33.0, 35.0, 91.0)   # Breite, Hoehe, Laenge des fahrbaren Vanilla-Campers (camper.pie)
made = []
for bid, feat, rots, flip, sc, name, weap, onbed in CARS:
    P, tris, page = load(find_feat(feat))
    if feat == "mijeep.pie":
        Q, tris = straight_jeep(tris)
    elif sc is None:
        Q = orient(P, rots, flip, tris=tris)
        ext = Q.max(0) - Q.min(0)
        Q = Q * np.array([VAN[0] / ext[0], VAN[1] / ext[1], VAN[2] / ext[2]])
    else:
        Q = orient(P, rots, flip, sc, tris=tris)
        if feat == "michevy.pie": tris = mirror_side_uv(Q, tris, good=1.0)
    ext = Q.max(0) - Q.min(0); zmin, zmax = Q[:, 2].min(), Q[:, 2].max(); H = Q[:, 1].max()
    if onbed:
        rear = Q[Q[:, 2] > zmin + 0.62 * ext[2]]
        rim = np.median(rear[rear[:, 1] > 0.4 * H, 1])                 # Oberkante der Ladeflaeche (Bordwand)
        con = (0.0, zmin + 0.80 * ext[2], rim - 4.0 - FEET)          # Fuesse auf dem Boden der Ladeflaeche, 4 unter der Bordwand
    else:
        con = (0.0, zmin + 0.56 * ext[2], H - 11.0 - FEET)            # Schuetze in der Dachluke (ab der Huefte sichtbar)
    conns = [con]
    if bid == "B2ScavChevy":
        Q, tris = roof_hatch(Q, tris, 0.0, con[1], 9.0, ((882 + 3) / 1024.0, (6 + 3) / 1024.0))   # Schwarz auf page-31-features-urban
    if bid == "B2ScavVan":
        Q, tris, tips = window_mgs(Q, tris)
        conns = [(t[0], t[2], t[1]) for t in tips]                     # Waffenpunkte: x, Tiefe, Hoehe
        weap = "BabaVanMG"
    fname = bid.lower().replace("b2scav", "scavcar_") + ".pie"
    save(os.path.join(CB, fname), Q, tris, page, conns)
    made.append((bid, fname, name, weap, ext, con, Q))

# ---------------------------------------------------------------- Werte
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, Wp, T = J("body"), J("weapons"), J("templates")
for wid, src in (("BabaPickupMG", "BabaNestMG"), ("BabaCarMG", "BabaTrikeMG")):
    w = copy.deepcopy(Wp[src])
    w.update({"id": wid, "name": "Pickup MG" if wid == "BabaPickupMG" else "Car MG", "model": "bbaamuzzle.pie", "mountModel": "scavcar_gunner.pie",
              "designable": 1})
    Wp[wid] = w
w = copy.deepcopy(Wp["BabaTrikeMG"])                       # Fenster-MG: Werte wie das Trike-MG, Laeufe im Van-Modell (kein eigenes Modell)
w.update({"id": "BabaVanMG", "name": "Van Window MG", "designable": 1}); w.pop("model", None); w.pop("mountModel", None)
Wp["BabaVanMG"] = w
for bid, fname, name, weap, ext, con, Q in made:
    b = copy.deepcopy(B["B2JeepBody"])
    if bid == "B2ScavVan": b["weaponSlots"] = 2
    big = bid == "B2ScavVan"
    b.update({"id": bid, "name": name, "model": fname, "designable": 1,
              "hitpoints": int(b.get("hitpoints", 120) * (1.6 if big else 1.0)), "weight": int(b.get("weight", 900) * (1.5 if big else 1.0)),
              "headlight": [round(ext[0] / 2 * 0.7, 2), round(Q[:, 1].max() * 0.4, 2), round(Q[:, 2].min(), 2)]})
    b.pop("propulsionExtraModels", None)
    B[bid] = b
    tid = bid.replace("B2Scav", "Scav") + "MG"
    T[tid] = {"available": True, "body": bid, "id": tid, "name": name, "propulsion": "BaBaProp", "type": "DROID",
              "weapons": [weap, weap] if bid == "B2ScavVan" else [weap]}
Wj("body", B); Wj("weapons", Wp); Wj("templates", T)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "B2ScavPickup" not in js:
    comps = ", ".join('"%s"' % c for c in [m[0] for m in made] + ["BabaPickupMG", "BabaCarMG", "BabaVanMG"])
    add = ('\ttry { var f1 = 0; try { f1 = playerData[P].faction; } catch (e2) {} if (!f1) { [%s].forEach(function (c) { makeComponentAvailable(c, P); }); } } catch (e) {}   // Scav-Fahrzeuge aus Kartenautos (22.11. 23:41)\n' % comps)
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
    open(M, "w", encoding="utf-8").write(js)
for bid, fname, name, weap, ext, con, Q in made:
    print("   %-14s %-22s L%.0f B%.0f H%.0f  Schuetze bei z %.0f, Fuss-Hoehe %.0f" % (bid, name, ext[2], ext[0], ext[1], con[1], con[2] + FEET))
print("Scav-Fahrzeuge aus Kartenautos: %d Ruempfe, Waffen BabaPickupMG/BabaCarMG (Schuetze scavcar_gunner.pie)" % len(made))
