"""infkneel.py OUT - Wunsch 21.11. 12:44: "Kreiere eine neue Infanterie-Schussanimation - ausgehend von den Scavenger-Infanteriesprites - im
Knien. Man kann es dort gut sehen, wie es aussehen soll. Dies bitte als alternierende Animation hinzufuegen. Aber! Solange sie in Graeben
und Stellungen sind (Sandsaecke), bitte NUR die bereits bestehende 'ueber Kopf'-Schussanimation verwenden."

Die Sprites (page-7-scavspr, Reihe "Schiessen im Knien"): rechtes Knie am Boden, Unterschenkel liegt nach hinten, linker Fuss flach vorn,
Unterschenkel senkrecht, Oberschenkel fast waagerecht; Oberkoerper aufrecht, Gewehr waagerecht im Anschlag an der Schulter.
 - Fuer jeden 3D-Infanteristen mit Ziel-Animation (fireknee3d<x>-aim.pie) entsteht aus seiner Schuss-Animation fireknee3d<x>.pie
   die kniende fireknee3d<x>-kneel.pie: Oberkoerper, Kopf, Arme und Waffe wie in der Schuss-Animation (Gewehr waagerecht vor der Brust
   bzw. Bazooka auf der Schulter, Bild fuer Bild mit Rueckstoss), nur um die Kniehoehe tiefer; die Beine knien (Gelenke aus den
   Modellen: Huefte = Oberkante Oberschenkel, Knie = Unterkante; Lage der Huefte am Becken aus der Ziel-Animation). Muendungsfeuer
   (Ebene ohne Bilder) wandert mit der Waffe.
 - Engine (component.cpp modFireVariant): ausserhalb von Graeben/Stellungen wechseln die Schuetzen zwischen der bisherigen Animation und
   der knienden (je Einheit und Gefecht); in Graeben, Gruben und an Sandsaecken nur die Ziel-Animation (Gewehr ueber die Deckung).
Laeuft NACH infbody.py (Arme der Ziel-Animation an den Schultern), VOR infscale.py.   infkneel.py OUT"""
import sys, os, glob, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as ap

TORSO, LEGS, WEAPON = 0, ((3, 4, -1.0), (7, 8, 1.0)), 9      # (Oberschenkel, Unterschenkel, Seite x) 0-basiert
UPPER = (0, 1, 2, 5, 6, 9)                                    # sinken mit dem Becken
KNEE_UP = 0.55                                                # Kniescheibe ueber dem Boden


def split_levels(text):
    L = text.split("\n")
    st = [i for i, l in enumerate(L) if l.startswith("LEVEL ")]
    return L[:st[0]], [L[a:b] for a, b in zip(st, st[1:] + [len(L)])]


def frames_of(bl):
    for i, l in enumerate(bl):
        if l.startswith("ANIMOBJECT"):
            n = int(l.split()[3])
            return i, [[int(x) for x in bl[i + 1 + k].split()[:7]] + [float(x) for x in bl[i + 1 + k].split()[7:10]] for k in range(n)]
    return None, []


def put_frames(bl, i, fr):
    for k, f in enumerate(fr):
        bl[i + 1 + k] = "\t%d %d %d %d %d %d %d %g %g %g" % tuple(f)


def points_of(bl):
    i = next(k for k, l in enumerate(bl) if l.startswith("POINTS"))
    n = int(bl[i].split()[1])
    return i, np.array([[float(v) for v in bl[i + 1 + k].split()[:3]] for k in range(n)])


def ends(P):
    """Gelenkmitte oben / unten eines Beinglieds (Grundstellung: Bein senkrecht)"""
    lo, hi = P[:, 1].min(), P[:, 1].max()
    top = P[P[:, 1] > hi - 0.35].mean(0); bot = P[P[:, 1] < lo + 0.35].mean(0)
    top[1], bot[1] = hi - 0.1, lo + 0.1
    return top, bot


def unit(v):
    return v / max(np.linalg.norm(v), 1e-9)


def frame_rot(a, f):
    """Drehung aus Achse a (Glied-Richtung) und Vorderseite f -> Spalten (Seite, a, Vorderseite)"""
    a = unit(a); f = unit(f - (f @ a) * a); s = np.cross(a, f)
    return np.stack([s, a, f], 1)


def bone(pivot_bind, end_bind, P_from, P_to, front):
    """Glied von pivot (Grundstellung) nach P_from, Richtung zu P_to, Vorderseite 'front' -> 4x4"""
    Bb = frame_rot(end_bind - pivot_bind, np.array([0.0, 0.0, 1.0]))     # Grundstellung blickt nach +z
    Bt = frame_rot(P_to - P_from, front)
    R = Bt @ Bb.T
    M = np.eye(4); M[:3, :3] = R; M[:3, 3] = P_from - R @ pivot_bind
    return M


def kneel_file(src, dst):
    t = open(src, encoding="latin-1").read()
    head, bl = split_levels(t)
    if len(bl) < 10:
        return False
    F0 = [frames_of(b) for b in bl]
    if any(F0[i][0] is None for i in range(10)):
        return False
    n = len(F0[TORSO][1])
    pts = [points_of(b)[1] if any(l.startswith("POINTS") for l in b) else None for b in bl]
    ground = min(pts[li][:, 1].min() for li in (4, 8))
    out = {li: [] for li in range(10)}
    # Blickrichtung: Waffe im Bild 0 (waagerecht)
    Mw0 = ap.frame_matrix(tuple(F0[WEAPON][1][0]))
    wp = (Mw0[:3, :3] @ pts[WEAPON].T).T + Mw0[:3, 3]
    tip = wp[np.argmin(wp[:, 2])]; butt = wp[np.argmax(wp[:, 2])]
    Fw = tip - butt; Fw[1] = 0.0; F = unit(Fw)
    up = np.array([0.0, 1.0, 0.0]); down = -up
    S = np.cross(up, F)                    # rechts (vom Schuetzen aus): F x up = links; up x F = rechts
    # Huefte im Becken-Raum (aus Bild 0 der Ziel-Animation)
    hip_loc, legs = {}, {}
    M10 = ap.frame_matrix(tuple(F0[TORSO][1][0]))
    for th, sh, side in LEGS:
        hb, kb = ends(pts[th]); kb2, fb = ends(pts[sh])
        Mt = ap.frame_matrix(tuple(F0[th][1][0]))
        hip_w = Mt[:3, :3] @ hb + Mt[:3, 3]
        hip_loc[th] = np.linalg.inv(M10) @ np.append(hip_w, 1.0)
        legs[th] = (hb, kb, kb2, fb, np.linalg.norm(kb - hb), np.linalg.norm(fb - kb2))
    # rechtes Bein (x > 0 in der Grundstellung -> Seite des Schuetzen?) - welches Bein kniet: das hintere (zur Schaftseite)
    th_kneel = min((th for th, _, _ in LEGS), key=lambda th: float((M10 @ hip_loc[th])[:3] @ F))
    for k in range(n):
        M1 = ap.frame_matrix(tuple(F0[TORSO][1][k]))
        # Tiefe: so, dass das kniende Knie bei senkrechtem Oberschenkel am Boden liegt
        hk = (M1 @ hip_loc[th_kneel])[:3]
        Lt = legs[th_kneel][4]
        drop = hk[1] - (ground + KNEE_UP + Lt * 0.97)
        D = np.eye(4); D[1, 3] = -drop
        for li in UPPER:
            out[li].append(D @ ap.frame_matrix(tuple(F0[li][1][k])))
        M1d = D @ M1
        for th, sh, side in LEGS:
            hb, kb, kb2, fb, Lt, Ls = legs[th]
            H = (M1d @ hip_loc[th])[:3]
            sx = float(np.sign(S @ (H - (M1d[:3, 3]))) or side)
            if th == th_kneel:
                # Oberschenkel fast senkrecht (leicht nach vorn), Knie am Boden; Unterschenkel liegt nach hinten, Zehen am Boden
                K = H + Lt * unit(down * 0.97 + F * 0.22 + S * sx * 0.10)
                K[1] = max(K[1], ground + KNEE_UP)
                A = K + Ls * unit(-F * 0.97 + down * 0.10 + S * sx * 0.05)
                A[1] = max(A[1], ground + 0.25)
            else:
                # Fuss flach vorn, Unterschenkel fast senkrecht, Oberschenkel nach vorn
                hsole = Ls                                  # Knie ueber dem Boden = Unterschenkel samt Fuss
                dy = H[1] - (ground + hsole)
                c = max(-0.6, min(0.95, dy / Lt))
                a_dir = unit(F * math.sqrt(max(0.0, 1 - c * c)) + down * c + S * sx * 0.12)
                K = H + Lt * a_dir
                A = K + Ls * unit(down + F * 0.08 + S * sx * 0.02)
            ft = np.cross(S, unit(K - H))
            if ft @ F < 0 and abs(unit(K - H) @ down) > 0.5: ft = -ft
            fs = np.cross(S, unit(A - K))
            if fs @ down < -0.2 and th == th_kneel: fs = -fs
            Mt = bone(hb, kb, H, K, ft if np.linalg.norm(ft) > 1e-3 else F)
            # Unterschenkel: Gelenk oben am Knie
            Ms = bone(kb2, fb, K, A, fs if np.linalg.norm(fs) > 1e-3 else F)
            out[th].append(Mt); out[sh].append(Ms)
    for li in range(10):
        i, fr = F0[li]
        put_frames(bl[li], i, [list(ap.matrix_to_frame(out[li][k], fr[k][0], tuple(fr[k][7:10]))) for k in range(n)])
    # Muendungsfeuer (Ebene ohne Bilder): mit der Waffe tiefer
    Mk = out[WEAPON][0] @ np.linalg.inv(Mw0)
    for li in range(10, len(bl)):
        if F0[li][0] is not None or pts[li] is None: continue
        i, P = points_of(bl[li])
        Q = (Mk[:3, :3] @ P.T).T + Mk[:3, 3]
        for k in range(len(Q)):
            bl[li][i + 1 + k] = "\t%.4f %.4f %.4f" % tuple(Q[k])
    open(dst, "w", encoding="latin-1", newline="").write("\n".join(head + [l for b in bl for l in b]))
    return True


if __name__ == "__main__":
    BD = os.path.join(sys.argv[1], "components", "bodies")
    n = 0
    for src in sorted(glob.glob(os.path.join(BD, "fireknee3d*.pie"))):
        if src.endswith(("-aim.pie", "-kneel.pie")) or not os.path.exists(src.replace(".pie", "-aim.pie")):
            continue
        if kneel_file(src, src.replace(".pie", "-kneel.pie")):
            n += 1
    print("Infanterie: kniende Schuss-Animation (wie die Sprites) fuer %d Modelle (fireknee3d*-kneel.pie)" % n)
