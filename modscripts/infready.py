"""infready.py OUT - Wunsch 18.11. 20:06 (Bildschirmfoto mit Sprite-Scavs und 3D-Scavs): "Siehst du hier im Vergleich, wie die Scavenger-
Sprites ihre Gewehre halten? Genauso sollte es auch bei allen 3D-Modellen sein."
Die Sprites halten das Gewehr mit beiden Haenden im Anschlag schraeg nach oben (20:23: "eher in 45-Grad-Winkel im Anschlag nach oben"),
die 3D-Modelle trugen es im Stehen und Laufen quer vor der Huefte.
 - Fuer jedes 3D-Infanterie-Modell exbloke3d*.pie (Scavs, Punks, Sunpunks, Dreadhawks, Bunkerbrecher, NP-Soldaten, MF-Besatzung) bekommen
   Stand (exbloke3d*) und Lauf (runanim3d*) die Oberkoerper-Haltung aus der Ruhestellung der eigenen Schuss-Animation (fireknee3d*,
   Bild 0 = ohne Rueckstoss): Oberkoerper leicht gedreht und vorgebeugt, beide Arme am Gewehr, Gewehr waagerecht nach vorn
   (Bunkerbrecher: Rohr auf der Schulter).
 - Gewehr (nicht das Bunkerbrecher-Rohr) dazu um die Hand am Griff auf 45 Grad nach oben gekippt; der vordere Arm folgt mit der Hand am
   Handschutz (zweigliedrig: Schulter fest, Ellbogen nach der alten Lage).
 - Das Becken bleibt Bild fuer Bild genau dort, wo Stand/Lauf es haben (Beine bleiben angesetzt, das Wippen beim Laufen bleibt); das
   Hin- und Herdrehen im Stand bleibt als Drehung dazu.
 - Ebenen (alle Modelle gleich): 1 Rumpf+Kopf, 2/3 und 6/7 Ober-/Unterarme, 4/5 und 8/9 Beine, 10 Waffe.
Laeuft NACH allen Skripten, die 3D-Infanterie anlegen (npsoldier, bbshoulder ...), VOR impostors.py.   infready.py OUT"""
import sys, os, glob, re, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as ap

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies")
TORSO, ARMS_WEAPON = 0, (1, 2, 5, 6, 9)      # 0-basiert
REST = 0                                      # Ruhebild der Schuss-Animation


def pelvis_centre(pts):
    lo = pts[:, 1].min()
    sel = pts[pts[:, 1] < lo + 2.0]
    return np.array([0.0, sel[:, 1].mean(), sel[:, 2].mean()])


UPPER = {1: 2, 5: 6}      # Oberarm -> Unterarm
WEAPON = 9
ELEVATION = math.radians(45.0)


def rot(axis, ang):
    a = np.asarray(axis, float); a = a / np.linalg.norm(a)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    M = np.eye(4); M[:3, :3] = np.eye(3) + math.sin(ang) * K + (1 - math.cos(ang)) * K @ K
    return M


def about(M, pivot):
    T = np.eye(4); T[:3, 3] = pivot; Ti = np.eye(4); Ti[:3, 3] = -np.asarray(pivot)
    return T @ M @ Ti


def align(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    c = np.cross(a, b); sn = np.linalg.norm(c)
    if sn < 1e-9:
        return np.eye(4)
    return rot(c, math.atan2(sn, float(a @ b)))


def tp(M, p):
    return M[:3, :3] @ p + M[:3, 3]


def ends(P):
    """Gelenkpunkte eines Arm-Teils in Grundstellung (Arm laeuft entlang x): innen, aussen"""
    ax = np.abs(P[:, 0])
    return P[ax < ax.min() + 0.6].mean(0), P[ax > ax.max() - 0.6].mean(0)


def elevate(fire_lv):
    """Weltlagen (Schussstellung) von Armen und Gewehr, Gewehr um die Griffhand auf 45 Grad hochgekippt"""
    Wm = {k: ap.frame_matrix(fire_lv[k]["frames"][REST]) for k in ARMS_WEAPON}
    GP = fire_lv[WEAPON]["points"]
    if len(GP) < 20:          # Bunkerbrecher-Rohr (12 Punkte): bleibt auf der Schulter
        return Wm
    rear, muzzle = tp(Wm[WEAPON], GP[GP[:, 1] < 1.0].mean(0)), tp(Wm[WEAPON], GP[GP[:, 1] > GP[:, 1].max() - 1.0].mean(0))
    d = (muzzle - rear) / np.linalg.norm(muzzle - rear)
    joints = {}
    for u, f in UPPER.items():
        s_, e_ = ends(fire_lv[u]["points"]); e2, h_ = ends(fire_lv[f]["points"])
        joints[u] = (tp(Wm[u], s_), tp(Wm[u], e_), tp(Wm[f], e2), tp(Wm[f], h_))
    # Griffhand = die naehere am Kolben, die andere haelt den Handschutz
    grip = min(UPPER, key=lambda u: np.linalg.norm(joints[u][3] - rear) - 0.0 * u)
    front = [u for u in UPPER if u != grip][0]
    pivot = joints[grip][3]
    ang = ELEVATION - math.asin(max(-1.0, min(1.0, d[1])))
    G = about(rot(np.cross(d, [0.0, 1.0, 0.0]), ang), pivot)
    out = dict(Wm)
    out[WEAPON] = G @ Wm[WEAPON]
    # vorderer Arm: Hand zur gekippten Stelle, Schulter fest
    S, E, E2, H = joints[front]
    Ht = tp(G, H)
    a, b = np.linalg.norm(E - S), np.linalg.norm(H - E2)
    dvec = Ht - S; dl = np.clip(np.linalg.norm(dvec), abs(a - b) + 1e-3, a + b - 1e-3); u_ = dvec / np.linalg.norm(dvec)
    pole = (E - S) - ((E - S) @ u_) * u_
    pole = pole / np.linalg.norm(pole) if np.linalg.norm(pole) > 1e-6 else np.array([0.0, -1.0, 0.0])
    ca = (a * a + dl * dl - b * b) / (2 * a * dl)
    Ep = S + a * (ca * u_ + math.sqrt(max(0.0, 1 - ca * ca)) * pole)
    RU = about(align(E - S, Ep - S), S)
    out[front] = RU @ Wm[front]
    F1 = RU @ Wm[UPPER[front]]
    E1, H1 = tp(RU, E2), tp(RU, H)
    RF = about(align(H1 - E1, (S + dl * u_) - E1), E1)
    out[UPPER[front]] = RF @ F1
    return out


def rebuild(text, fire_lv):
    lv = ap.levels(text)
    assert len(lv) >= 10 and len(fire_lv) >= 10, "unerwarteter Aufbau"
    Ft = ap.frame_matrix(fire_lv[TORSO]["frames"][REST])
    Wn = elevate(fire_lv)
    rel = {k: np.linalg.inv(Ft) @ Wn[k] for k in ARMS_WEAPON}
    c = pelvis_centre(lv[TORSO]["points"])
    frames_t = lv[TORSO]["frames"]
    R0 = ap.frame_matrix(frames_t[0])[:3, :3]
    new_t, new = [], {k: [] for k in ARMS_WEAPON}
    for j, fr in enumerate(frames_t):
        M = ap.frame_matrix(fr)
        R = M[:3, :3] @ R0.T @ Ft[:3, :3]          # Schussstellung + Drehung dieses Bildes gegenueber Bild 0 (Hin- und Herdrehen)
        p = M[:3, :3] @ c + M[:3, 3]              # Becken dieses Bildes
        N = np.eye(4); N[:3, :3] = R; N[:3, 3] = p - R @ c
        new_t.append(ap.matrix_to_frame(N, fr[0], fr[7:10]))
        for k in ARMS_WEAPON:
            fk = lv[k]["frames"][j]
            new[k].append(ap.matrix_to_frame(N @ rel[k], fk[0], fk[7:10]))
    text = ap.set_frames(text, TORSO, new_t)
    for k in ARMS_WEAPON:
        text = ap.set_frames(text, k, new[k])
    return text


n = 0
for stand in sorted(glob.glob(os.path.join(BD, "exbloke3d*.pie"))):
    t = open(stand, encoding="latin-1").read()
    ev = dict(re.findall(r"^EVENT (\d) (\S+)", t, re.M))
    run, fire = ev.get("1"), ev.get("2")
    if not fire or not os.path.exists(os.path.join(BD, fire)):
        continue
    fire_lv = ap.levels(open(os.path.join(BD, fire), encoding="latin-1").read())
    for path in (stand, os.path.join(BD, run) if run else None):
        if path is None or not os.path.exists(path):
            continue
        txt = open(path, encoding="latin-1").read()
        open(path, "w", encoding="latin-1", newline="").write(rebuild(txt, fire_lv))
        n += 1
print("Infanterie im Anschlag (Gewehr 45 Grad nach oben wie die Sprites): %d Stand-/Laufanimationen" % n)
