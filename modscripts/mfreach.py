"""mfreach.py OUT - (Wunsch 21.11. 15:25 "Denkst du die Combots funktionieren so? Ich denke nicht...") Schlagweite der Nahkampfarme aus den
MF-Animationen selbst: im Video schlug der Rimtech-Combot 1,5-2 Felder vor dem Gegner in die Luft (Duell ab 2 Feldern, Waffenreichweite
1,5 Felder - beides geschaetzt). Hier wird je Arm und Angriffsanimation gemessen, wie weit die Waffe im Treffer-Moment (MF-Ereignis 0x200)
vor dem Combot ist (Skelett wie die Engine/mfanim3: Kampfhaltung attackidlestill + Angriff, Grund-Torso und -Beine).

Schreibt:
 * parts.json je Nahkampfarm "rch": {Animation: [Schlagweite, Treffer-Moment s]} und st["rch"] = Median (MF-Einheiten, vorn = -z)
 * parts.json "front": Brusttiefe des Grund-Combots (MF-Einheiten) - die Engine (modduel) rechnet Abstand = Schlagweite + Brusttiefe
 * weapons.json: longRange der Nahkampfarme = strike_mf(Schlagweite) x Massstab - so weit laeuft Warzone heran, bevor der
   Combot zuschlaegt (die Klinge trifft den Gegner, statt vor ihm die Luft zu schneiden)
Laeuft NACH mfmirror.py (fertige Teile, gespiegelt) und conceptarms.py.   mfreach.py OUT"""
import sys, os, json, math, bisect
import numpy as np

OUT = sys.argv[1]
MD = os.path.join(OUT, "mfmodular")
BD = os.path.join(OUT, "components", "bodies")
PJ = json.load(open(os.path.join(MD, "parts.json")))
AJ = json.load(open(os.path.join(MD, "anims.json")))
PARTS = {p["id"]: p for p in PJ["parts"]}
S = PJ.get("scale", 1.8)
SHOW = PJ.get("show", 1.0)
MIR = PJ.get("mirrored", 0)
K = math.pi / 180


def rx(a): c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
def ry(a): c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
def rz(a): c, s = math.cos(a), math.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
def euler(d): return rz(d[2] * K) @ rx(d[0] * K) @ ry(d[1] * K)


def dec(w, ax):
    v = (w >> (10 * ax)) & 1023
    return (v - 1024 if v >= 512 else v) * 360 / 1024


def w180(d):
    d = math.fmod(d + 180, 360)
    if d < 0: d += 360
    return d - 180


class Pose:
    def __init__(s): s.root = np.array([0, -0.6, 21.2]); s.a = np.zeros((32, 3))


def apply(Pz, an, t, loop):
    a = AJ["anims"][an]; nf = a["nf"]; T = a["T"]
    t = math.fmod(t, T) if loop else min(max(t, 0), T)
    if "t" in a:
        ts = a["t"]; f1 = min(max(bisect.bisect_right(ts, t), 1), nf - 1); f0 = f1 - 1; d = ts[f1] - ts[f0]
        fr = min(max((t - ts[f0]) / d, 0), 1) if d > 1e-6 else 0
    else:
        fp = t / T * (nf - 1); f0 = min(int(fp), nf - 1); f1 = min(f0 + 1, nf - 1); fr = 0 if f0 == nf - 1 else fp - f0
    Sl = a["s"]; wt = a.get("wt", [1] * len(Sl))
    for i, sl in enumerate(Sl):
        w = min(1, wt[i])
        if w <= 0: continue
        if wt[i] >= 0.99: w = 1
        w0 = a["w"][f0][i]; w1 = a["w"][f1][i]
        for ax in range(3):
            v0 = dec(w0, ax); v1 = dec(w1, ax); v = v0 + w180(v1 - v0) * fr
            Pz.a[sl][ax] += w180(v - Pz.a[sl][ax]) * w
    if 0 in Sl:
        r = np.array(a["p"][f0]) + (np.array(a["p"][f1]) - np.array(a["p"][f0])) * fr
        i0 = Sl.index(0); w = 1 if wt[i0] >= 0.99 else min(1, wt[i0])
        Pz.root = Pz.root + (r - Pz.root) * w


def bones_of(part):
    if "bones" in part: return part["bones"]
    n = len(part["pies"]); b = 18 if part.get("side", 1) < 0 else 13; ch = part.get("chain", [[0, 0, 0], [0, 0, 0]])
    B = [[b, -1, 0, 0, 0, 0, 0, 0], [b + 1, 0] + list(ch[0]) + [0, 0, 0], [b + 2, 1] + list(ch[1]) + [0, 0, 0]]
    return (B + [[31, 2, 0, 0, 0, 0, 0, 0]] * n)[:n]


def xf(part, rootR, rootP, Pz, shift=0):
    out = []
    for i, b in enumerate(bones_of(part)):
        sl = b[0]
        if shift and 13 <= sl <= 22: sl += shift
        ang = Pz.a[sl] if sl < 28 else np.zeros(3)
        off = np.array(b[2:5])
        if i == 0 or b[1] < 0:
            p = rootP if i == 0 else rootP + rootR @ off; R = rootR @ euler(ang)
        else:
            pR, pp = out[b[1]]; p = pp + pR @ off; R = pR @ euler(ang)
        out.append((R, p))
    return out


def assemble(Pz, legs, torso, arm, side):
    L = PARTS[legs]; T = PARTS[torso]
    rp = Pz.root.copy(); rp[2] -= L.get("ground", 0)
    lx = xf(L, np.eye(3), rp, Pz)
    tr = (lx[0][0], lx[0][1] + lx[0][0] @ np.array(L.get("mount", [0, 0, 0])))
    tx = xf(T, tr[0], tr[1], Pz)
    a = PARTS[arm]; pb = 18 if 18 <= bones_of(a)[0][0] <= 22 else 13; wb = 13 if side > 0 else 18
    sh = T["shR"] if side > 0 else T["shL"]
    return xf(a, tx[0][0], tx[0][1] + tx[0][0] @ np.array(sh), Pz, wb - pb), lx, tx


C = np.array([[1, 0, 0], [0, 0, 1], [0, 1 if MIR else -1, 0]], float)
def toModel(v): return np.array([v[0], v[2], v[1]]) if MIR else np.array([v[0], v[2], -v[1]])


_pc = {}
def points(name):
    if name not in _pc:
        P = []
        try:
            L = open(os.path.join(BD, name), encoding="latin-1").read().replace("\r", "").split("\n")
            i = 0
            while i < len(L):
                t = L[i].split()
                if t and t[0] == "POINTS":
                    n = int(t[1])
                    for k in range(n): P.append([float(x) for x in L[i + 1 + k].split()[:3]])
                    i += n
                i += 1
        except OSError:
            pass
        _pc[name] = np.array(P) if P else np.zeros((0, 3))
    return _pc[name]


def piece_pts(part, X):
    out = []
    bb = bones_of(part)
    for i, (R, p) in enumerate(X):
        pts = points(part["pies"][i])
        if len(pts) == 0: continue
        rel = np.array(bb[i][5:8]) if len(bb[i]) >= 8 else np.zeros(3)
        RE = C @ R @ C.T
        out.append((RE @ (pts - toModel(rel) * S).T).T + toModel(p) * S)
    return np.concatenate(out) if out else np.zeros((0, 3))


def t_hit(a):
    for t, c in a["ev"]:
        if c & 0x200: return t
    return None


def base_pose():
    Pz = Pose(); apply(Pz, AJ["base"]["attackidlestill"], 0.5, True); return Pz


# Brusttiefe des Grund-Combots (Kampfhaltung): wie weit ragen Torso/Beine nach vorn
_bp = base_pose()
_x, lx, tx = assemble(_bp, "Basic_L0", "Basic_T0", "Basic_A0", 1)
body = np.concatenate([piece_pts(PARTS["Basic_L0"], lx), piece_pts(PARTS["Basic_T0"], tx)])
FRONT = float(-body[:, 2].min()) / S
PJ["front"] = round(FRONT, 2)

arms_anim = AJ.get("arms", {})
done = 0
rch_by_weapon = {}
for p in PJ["parts"]:
    if p["kind"] != "arm" or not p.get("st", {}).get("melee"): continue
    # wie die Engine (modcombot attacksOf): eigene Angriffe der Seite, sonst die allgemeinen (animoverlay) derselben Seite
    sd = "R" if p.get("side", 1) > 0 else "L"
    keys = arms_anim.get(p.get("anim", p["file"]), {}).get(sd) or arms_anim.get("animoverlay", {}).get(sd) or []
    res = {}
    for key in keys:
        a = AJ["anims"][key]; th = t_hit(a)
        if th is None: continue
        # Verlauf der Waffenspitze (vorn = -z) mit 30 Bildern/s; der Treffer-Moment ist die weiteste Streckung nahe dem MF-Ereignis
        # 0x200 (das Ereignis selbst liegt 0,1-0,2 s VOR dem Auftreffen - dort holt die Klinge noch aus, siehe Pruefung 21.11.)
        best, imp = -1e9, th
        for i in range(int(a["T"] * 30) + 1):
            tt = i / 30.0
            if tt < th - 0.1 or tt > th + 0.5: continue
            Pz = base_pose(); apply(Pz, key, tt, False)
            X, _, _ = assemble(Pz, "Basic_L0", "Basic_T0", p["id"], p.get("side", 1))
            q = piece_pts(p, X)
            if len(q) and float(-q[:, 2].min()) > best: best, imp = float(-q[:, 2].min()), tt
        res[key] = [round(best / S, 2), round(imp, 3)]
    if not res: continue
    p["rch"] = res
    med = float(np.median([v[0] for v in res.values()]))
    p["st"]["rch"] = round(med, 2)
    rch_by_weapon["MFA_" + p["id"]] = med
    done += 1
json.dump(PJ, open(os.path.join(MD, "parts.json"), "w"))

def strike_mf(reach):
    """Abstand der Mittelpunkte beim Zuschlagen (MF-Einheiten): die Klinge geht ein gutes Stueck in den Gegner hinein (3/4 der weitesten
    Streckung + halbe Brusttiefe), die Koerper beruehren sich aber nicht (mindestens zwei Brusttiefen + 2)"""
    return max(2.0 * FRONT + 2.0, 0.75 * reach + 0.5 * FRONT)


# Waffenreichweite der Nahkampfarme = Abstand der Mittelpunkte, bei dem die Klinge den Gegner trifft
WP = os.path.join(OUT, "stats", "weapons.json")
W = json.load(open(WP, encoding="utf-8"))
nw = 0
for wid, med in rch_by_weapon.items():
    if wid in W:
        W[wid]["longRange"] = int(round(strike_mf(med) * S * SHOW))
        W[wid]["shortRange"] = min(W[wid].get("shortRange", 128), W[wid]["longRange"])
        nw += 1
json.dump(W, open(WP, "w", encoding="utf-8"), indent="\t", sort_keys=True)
_ex = sorted(rch_by_weapon.items())[:0]
print("Schlagweite: %d Nahkampfarme gemessen, Brusttiefe %.1f MF; Reichweite neu fuer %d Waffen (z. B. %s)" % (
    done, FRONT, nw, ", ".join("%s %d" % (k[4:], W[k]["longRange"]) for k in list(rch_by_weapon)[:6] if k in W)))
