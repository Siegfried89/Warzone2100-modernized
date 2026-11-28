"""bbshoulder.py OUT - Wunsch 17.11. 16:43: "Panzerabwehr (Bunker Buster) ... Fuer diese: eine Ueber-die-Schulter-Feueranimation kreieren."
und "ueberpruefe nochmal, ob wirklich alle Panzerabwehr-Modelle die weisse Bunker-Buster-Farbe bei der Waffe haben".
 - Feuer-Pose aller Bazooka-Infanteristen (fireknee3d*b.pie): das Rohr liegt AUF der Schulter (hoeher, nach hinten geschoben, etwas nach
   aussen neben den Kopf), beide Arme sind dazu im Schultergelenk angehoben (vordere Hand am Rohr, hintere am Griff); der Muendungsblitz
   sitzt wieder vorn am Rohr. Gerechnet wie die Engine (animpose.py), jedes Animationsbild einzeln.
 - Rohr: auf allen Bazooka-Texturseiten der Rohr-Ausschnitt mit den Vanilla-Pixeln (22.11. 20:37; vorher auf Weiss aufgehellt).
Laeuft NACH more.py, scavyelbb.py, npsoldier.py.   bbshoulder.py OUT"""
import sys, os, glob, math
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as A

OUT = sys.argv[1]
B = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
SHIFT = np.array([1.2, 3.0, 3.0])     # Rohr: nach aussen, nach oben (auf die Schulter), nach hinten (Mitte ueber der Schulter)
RAISE = math.radians(24.0)            # Arme im Schultergelenk anheben


def rot_x(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def about(J, R):
    """4x4: Drehung R um den Punkt J"""
    M = np.eye(4); M[:3, :3] = R; M[:3, 3] = J - R @ J
    return M


def shoulder(text):
    lv = A.levels(text)
    if len(lv) < 11 or any(l["anim"] is None for l in lv[:10]):
        return None
    T = np.eye(4); T[:3, 3] = SHIFT
    # Rohr (Ebene 10)
    text = A.set_frames(text, 9, [A.matrix_to_frame(T @ A.frame_matrix(fr), fr[0], fr[7:10]) for fr in lv[9]["frames"]])
    # Arme: Ebenen 2/3 und 6/7 um das Schultergelenk (inneres Ende des Oberarms) anheben
    for up, fore in ((1, 2), (5, 6)):
        P = lv[up]["points"]
        inner = P[np.argmin(np.abs(P[:, 0]))]
        joint_local = np.array([inner[0], P[:, 1].max() - 0.4, 0.0])
        new_up, new_fore = [], []
        for fu, ff in zip(lv[up]["frames"], lv[fore]["frames"]):
            Mu = A.frame_matrix(fu)
            J = Mu[:3, :3] @ joint_local + Mu[:3, 3]
            Rm = about(J, rot_x(RAISE))
            new_up.append(A.matrix_to_frame(Rm @ Mu, fu[0], fu[7:10]))
            new_fore.append(A.matrix_to_frame(Rm @ A.frame_matrix(ff), ff[0], ff[7:10]))
        text = A.set_frames(text, up, new_up)
        text = A.set_frames(text, fore, new_fore)
    # Muendungsblitz (Ebene 11, ohne eigene Animation): Punkte mitschieben
    L = text.split("\n")
    i11 = L.index(next(l for l in L if l.startswith("LEVEL 11")))
    ip = i11 + 1
    while not L[ip].startswith("POINTS"): ip += 1
    n = int(L[ip].split()[1])
    for k in range(n):
        x, y, z = (float(v) for v in L[ip + 1 + k].split()[:3])
        L[ip + 1 + k] = "\t%.4f %.4f %.4f" % (x + SHIFT[0], y + SHIFT[1], z + SHIFT[2])
    return "\n".join(L)


def whiten(page):
    """Rohr-Ausschnitt (wie bbtube.paste_bb: 12x12 bei (72,264), 16x49 bei (90,264)) mit den Vanilla-Pixeln (page-17-droid-weapons,
    Helligkeit wie im Original). (Wunsch 22.11. 20:37 "die extrem helle Panzerfaust ... bitte die Vanilla-Textur/Helligkeitswerte benutzen":
    das fruehere Aufhellen auf Weiss (17.11.) ist zurueckgenommen.) Nur die farbigen Randspalten aus dem Atlas werden vom Nachbarn ersetzt."""
    import bbtube
    p = os.path.join(TP, page)
    img = Image.open(p).convert("RGBA")
    if img.size[1] < 330: return False
    im = np.array(bbtube.paste_bb(img)).astype(float)
    for (x0, y0, w, h) in ((72, 264, 12, 12), (90, 264, 16, 49)):
        im[y0:y0 + h, x0, :3] = im[y0:y0 + h, x0 + 1, :3]
        im[y0:y0 + h, x0 + w - 1, :3] = im[y0:y0 + h, x0 + w - 2, :3]
    Image.fromarray(im.astype(np.uint8), "RGBA").save(p)
    return True


# Bazooka-Modelle: Ruempfe aller Vorlagen mit dem Bunkerbrecher (BabaBB), samt abwechselnden Modellen; deren Feuer-Pose (EVENT 2)
import json
ST = os.path.join(OUT, "stats")
Bd = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8")) if os.path.exists(os.path.join(ST, "body.json")) else {}
Tp = json.load(open(os.path.join(ST, "templates.json"), encoding="utf-8")) if os.path.exists(os.path.join(ST, "templates.json")) else {}
models = set()
for t in Tp.values():
    if isinstance(t, dict) and "BabaBB" in (t.get("weapons") or []) and t.get("body") in Bd:
        b = Bd[t["body"]]
        models.add(b.get("model", "")); models.update(b.get("alternativeModels", []) or [])
if not models:   # Test ohne Werte: alle exbloke3d*b
    models = {os.path.basename(f) for f in glob.glob(os.path.join(B, "exbloke3d*b.pie"))}
done, pages = [], set()
for m in sorted(x for x in models if x):
    f = os.path.join(B, m)
    if not os.path.exists(f): continue
    t = open(f, encoding="latin-1").read()
    pg = next((l.split()[2] for l in t.split("\n") if l.startswith("TEXTURE")), None)
    if pg: pages.add(pg)
    ev = next((l.split()[2] for l in t.split("\n") if l.startswith("EVENT 2")), None)
    if not ev or not os.path.exists(os.path.join(B, ev)) or ev in done: continue
    s = shoulder(open(os.path.join(B, ev), encoding="latin-1").read())
    if s is None: continue
    open(os.path.join(B, ev), "w", encoding="latin-1", newline="\n").write(s)
    done.append(ev)
white = [p for p in sorted(pages) if whiten(p)]
print("Bazooka ueber der Schulter: %s; Vanilla-Rohr auf %s" % (", ".join(done), ", ".join(white)))
