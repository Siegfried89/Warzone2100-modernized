"""animpose.py - Hilfen fuer PIE-Animationen (ANIMOBJECT je Ebene) wie die Engine sie rechnet (display3d levelAnimMatrix):
M = T(pos) * Rx(pitch) * Ry(direction) * Rz(roll); Datei: pos (x, y, z)/1000 -> Modell (x, z, y); pitch = -rx, direction = -rz, roll = -ry (Grad/1000).
  levels(text) -> Liste von Ebenen: dict(points=Nx3, polys=[Zeilen], frames=[(f, px,py,pz, rx,ry,rz, sx,sy,sz)], anim=(time,cycles,frames) | None, head, tail)
  frame_matrix(fr) -> 4x4 (Modellraum)
  matrix_to_frame(M, f, scale) -> Dateizeile-Werte
  flatten(text, frame) -> einstufige PIE mit allen Ebenen im angegebenen Bild (zum Ansehen mit pieview)"""
import math
import numpy as np


def _rx(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def _ry(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def _rz(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def frame_matrix(fr):
    f, px, py, pz, rx, ry, rz = fr[:7]
    pitch, direction, roll = math.radians(-rx / 1000.0), math.radians(-rz / 1000.0), math.radians(-ry / 1000.0)
    R = _rx(pitch) @ _ry(direction) @ _rz(roll)
    M = np.eye(4); M[:3, :3] = R; M[:3, 3] = (px / 1000.0, pz / 1000.0, py / 1000.0)
    return M


def matrix_to_frame(M, f, scale=(1, 1, 1)):
    R = M[:3, :3]
    # R = Rx(a) Ry(b) Rz(c):  R[0,2] = sin b; R[0,0] = cos b cos c; R[0,1] = -cos b sin c; R[1,2] = -sin a cos b; R[2,2] = cos a cos b
    b = math.asin(max(-1.0, min(1.0, R[0, 2])))
    if abs(math.cos(b)) > 1e-6:
        a = math.atan2(-R[1, 2], R[2, 2]); c = math.atan2(-R[0, 1], R[0, 0])
    else:
        a = math.atan2(R[2, 1], R[1, 1]); c = 0.0
    pitch, direction, roll = math.degrees(a), math.degrees(b), math.degrees(c)
    p = M[:3, 3]
    return (f, int(round(p[0] * 1000)), int(round(p[2] * 1000)), int(round(p[1] * 1000)),
            int(round(-pitch * 1000)), int(round(-roll * 1000)), int(round(-direction * 1000)), scale[0], scale[1], scale[2])


def levels(text):
    L = text.split("\n")
    out = []
    i = 0
    cur = None
    while i < len(L):
        t = L[i].split()
        if t and t[0] == "LEVEL":
            cur = dict(start=i, points=None, polys=[], frames=[], anim=None, conn=[])
            out.append(cur)
        elif cur is not None and t and t[0] == "POINTS":
            n = int(t[1]); cur["points"] = np.array([[float(v) for v in L[i + 1 + k].split()[:3]] for k in range(n)]); i += n
        elif cur is not None and t and t[0] == "POLYGONS":
            n = int(t[1]); cur["polys"] = L[i + 1:i + 1 + n]; i += n
        elif cur is not None and t and t[0] == "ANIMOBJECT":
            cur["anim"] = (int(t[1]), int(t[2]), int(t[3])); cur["anim_line"] = i
            n = int(t[3])
            for k in range(n):
                v = L[i + 1 + k].split()
                cur["frames"].append(tuple([int(x) for x in v[:7]] + [float(x) for x in v[7:10]]))
            i += n
        i += 1
    return out


def set_frames(text, level_index, frames):
    """ersetzt die ANIMOBJECT-Bilder der Ebene (0-basiert)"""
    L = text.split("\n")
    lv = levels(text)[level_index]
    i = lv["anim_line"]
    n = lv["anim"][2]
    assert len(frames) == n
    new = ["\t%d %d %d %d %d %d %d %g %g %g" % fr for fr in frames]
    L[i + 1:i + 1 + n] = new
    return "\n".join(L)


def flatten(text, frame, page=None):
    head = []
    for l in text.split("\n"):
        if l.startswith("LEVELS"): break
        if l.startswith("EVENT"): continue
        head.append(l)
    pts, pol = [], []
    for lv in levels(text):
        if lv["points"] is None: continue
        P = lv["points"]
        if lv["frames"]:
            fr = lv["frames"][frame % len(lv["frames"])]
            if fr[7] == -1.0: continue
            M = frame_matrix(fr)
            P = (M[:3, :3] @ P.T).T + M[:3, 3]
        off = len(pts)
        pts += [tuple(p) for p in P]
        for l in lv["polys"]:
            t = l.split(); c = int(t[1])
            idx = [str(int(x) + off) for x in t[2:2 + c]]
            pol.append("\t" + " ".join(t[:2] + idx + t[2 + c:]))
    out = [h for h in head if not h.startswith("INTERPOLATE")] + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    out += ["\t%.4f %.4f %.4f" % p for p in pts] + ["POLYGONS %d" % len(pol)] + pol
    return "\n".join(out) + "\n"
