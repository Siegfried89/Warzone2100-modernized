"""crouchrun.py OUT - (Wunsch 26.11. 19:32) "Die nach vorne gebeugte Animation sieht schlecht aus. Das ganze Modell lehnt sich stark nach
vorne, statt nur der Oberkoerper und Kopf. Die Beinbewegung ist eigentlich ok, aber ohne das Lehnen unten."
Bisher kippte die Engine beim Laufen die ganze Figur um 26 Grad (modrecoil::duck, seit 26.11. aus). Jetzt steckt das Ducken in den
Laufanimationen der Rodin-Infanterie (runanim3d*.pie): Rumpf mit Kopf, beide Arme und die Waffe neigen sich um 16 Grad weiter nach vorn
(zusammen 24 Grad) - Drehpunkt ist in jedem Bild die Hueftmitte (zwischen den Hueftgelenken), Beine und Fuesse bleiben genau wie bisher.
Nur Rodin-Figuren (12 Ebenen, beim Kollektiv 13 mit dem Leucht-Auge, Rumpf mit 8 Grad Grundneigung); schon geduckte Dateien werden erkannt und nicht doppelt geneigt.
NACH lowpolydefault.py/rodinonly.py (dann heissen die Low-Poly-Fassungen wie die Originale), VOR impostors.py/glowlevels.py.   crouchrun.py OUT"""
import sys, os, glob, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as ap

OUT = sys.argv[1]
EXTRA = 16.0
UPPER = (0, 1, 2, 5, 6, 9)      # trunk, armUL, armFL, armUR, armFR, Waffe (Ebenenfolge wie rodinscav.LEVEL_ORDER)
THIGHS = (3, 7)


def rx(a):
    c, s = math.cos(a), math.sin(a)
    M = np.eye(4); M[1, 1] = c; M[1, 2] = -s; M[2, 1] = s; M[2, 2] = c
    return M


def T(v):
    M = np.eye(4); M[:3, 3] = v
    return M


def apply(path, extra=EXTRA):
    txt = open(path, encoding="latin-1").read()
    lv = ap.levels(txt)
    if len(lv) not in (12, 13) or any(l["anim"] is None for l in lv[:12]):
        return "uebersprungen (keine Rodin-Figur)"
    upper = list(UPPER)
    if len(lv) == 13 and lv[12]["anim"] is not None:
        upper.append(12)   # Leucht-Ebene (glowlevels.py, z. B. Kollektiv-Auge am Kopf) folgt dem Rumpf
    lean0 = np.mean([fr[4] for fr in lv[0]["frames"]]) / 1000.0
    if lean0 > 15.0:
        return "schon geduckt (%.0f Grad)" % lean0
    if not 5.0 <= lean0 <= 11.0:
        return "uebersprungen (Rumpfneigung %.1f Grad)" % lean0
    nf = lv[0]["anim"][2]
    tops = []
    for li in THIGHS:
        P = lv[li]["points"]; y = P[:, 1]
        tops.append(P[y >= y.max() - (y.max() - y.min()) * 0.15].mean(0))
    R = rx(math.radians(-extra))
    new = {li: [] for li in upper}
    for f in range(nf):
        hc = np.zeros(3)
        for li, top in zip(THIGHS, tops):
            M = ap.frame_matrix(lv[li]["frames"][f])
            hc += (M @ np.append(top, 1.0))[:3] * 0.5
        D = T(hc) @ R @ T(-hc)
        for li in upper:
            fr = lv[li]["frames"][f]
            M = D @ ap.frame_matrix(fr)
            new[li].append(ap.matrix_to_frame(M, fr[0], fr[7:10]))
    for li in upper:
        txt = ap.set_frames(txt, li, new[li])
    open(path, "w", encoding="latin-1", newline="\n").write(txt)
    return "geduckt (%.0f -> %.0f Grad)" % (lean0, lean0 + extra)


if __name__ == "__main__":
    n = 0
    for p in sorted(glob.glob(os.path.join(OUT, "components", "bodies", "runanim3d*.pie"))):
        r = apply(p)
        if r.startswith("geduckt"): n += 1
        print("  %s: %s" % (os.path.basename(p), r))
    print("Laufen geduckt (nur Oberkoerper): %d Animationen" % n)
