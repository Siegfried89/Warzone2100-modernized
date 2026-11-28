"""scavwheels.py OUT - (Wunsch 22.11. 23:16) neues Laufwerk "Scavenger Wheels" (wheeledB-Scav): "Unsere Scavenger-Raeder (die du fuer den
mobilen Nuklearwerfer gemacht hast - die schwarzen, leicht abgekanteten Raeder). Sie sollen sich an die Laenge anpassen wie alle bisherigen
Vanilla-Antriebe - da sind es ja auch mehr oder weniger Raeder, mehr oder weniger gross, je nachdem wie gross und lang der Rumpf ist."
 - Raeder genau wie modtelwheels.pie (nuketel.py): 22-eckig, Radbild des Python-Rads, dunkle Reifenflanke (page-16-droid-drives).
 - Je Rumpf ein eigenes Modell (components/prop/msw_<rumpf>.pie). (23:41 "Die Zahl der Achsen und deren Position entnimmst du bitte den
   regulaeren Vanilla-Raedern"): Achszahl, Lage der Achsen und Radgroesse kommen aus dem Vanilla-Radmodell des Rumpfes (prlwhl1 leicht:
   2 Achsen, prmwhl1 mittel: 3, prhwhl1 schwer: 3, prswhl1 super: 4) - dort sind die Raeder auf die Seitenflaechen des Radkastens gemalt;
   die Radnaben auf der Textur werden auf die Seitenflaechen zurueckgerechnet. Spur und Breite = Radkasten. Der Atomraketen-Traeger
   behaelt seine 8 Achsen (modtelwheels.pie).
 - Werte wie die Pluenderer-Raeder (wheeled01-Scav, Tempo/Gewicht der normalen Raeder); ab Spielbeginn baubar.
NACH scavspeed.py.   scavwheels.py OUT"""
import sys, os, json, math, re
import numpy as np

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
CP = os.path.join(OUT, "components", "prop")
os.makedirs(CP, exist_ok=True)
PID = "wheeledB-Scav"
DIRS = [os.path.join(OUT, "components", d) for d in ("prop", "bodies")] + \
       ["/tmp/claude-0/cmp/%s/components/%s" % (b, d) for b in ("mp", "base") for d in ("prop", "bodies")]


def find(name):
    for d in DIRS:
        if not os.path.isdir(d): continue
        for f in os.listdir(d):
            if f.lower() == name.lower(): return os.path.join(d, f)
    return None


def points(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n"); P = []
    for i, l in enumerate(L):
        if l.startswith("POINTS"):
            n = int(l.split()[1]); P += [list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)]
    return np.array(P, float)


class Mesh:
    def __init__(self): self.p, self.t = [], []
    def v(self, x, y, z): self.p.append((x, y, z)); return len(self.p) - 1
    def quad(self, a, b, c, d, uv, center):
        ia, ib, ic, id_ = (self.v(*a), self.v(*b), self.v(*c), self.v(*d))
        P = [np.array(q) for q in (a, b, c, d)]
        n = np.cross(P[1] - P[0], P[2] - P[0]); out = (P[0] + P[2]) / 2 - np.array(center)
        if np.dot(n, out) < 0:
            self.t.append((ia, ic, ib, uv[0], uv[2], uv[1])); self.t.append((ia, id_, ic, uv[0], uv[3], uv[2]))
        else:
            self.t.append((ia, ib, ic, uv[0], uv[1], uv[2])); self.t.append((ia, ic, id_, uv[0], uv[2], uv[3]))
    def wheel(self, cx, cy, cz, r, w, hub, tread, n=22):
        """wie nuketel.py: Rad mit Achse entlang x, Radscheiben (Radbild) und Laufflaeche (Reifenflanke)"""
        (hu, hv, hr), (t0u, t0v, t1u, t1v) = hub, tread
        c = (cx, cy, cz)
        for side in (-1.0, 1.0):
            xs = cx + side * w / 2.0
            ctr = self.v(xs, cy, cz)
            ring = [self.v(xs, cy + r * math.sin(2 * math.pi * k / n), cz + r * math.cos(2 * math.pi * k / n)) for k in range(n)]
            for k in range(n):
                a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
                uvc = (hu, hv); uv0 = (hu + hr * math.cos(a0), hv - hr * math.sin(a0)); uv1 = (hu + hr * math.cos(a1), hv - hr * math.sin(a1))
                A = np.array(self.p[ctr]); B = np.array(self.p[ring[k]]); C = np.array(self.p[ring[(k + 1) % n]])
                if np.cross(B - A, C - A)[0] * side < 0:
                    self.t.append((ctr, ring[(k + 1) % n], ring[k], uvc, uv1, uv0))
                else:
                    self.t.append((ctr, ring[k], ring[(k + 1) % n], uvc, uv0, uv1))
        for k in range(n):
            a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p00 = (cx - w / 2, cy + r * math.sin(a0), cz + r * math.cos(a0)); p01 = (cx + w / 2, cy + r * math.sin(a0), cz + r * math.cos(a0))
            p11 = (cx + w / 2, cy + r * math.sin(a1), cz + r * math.cos(a1)); p10 = (cx - w / 2, cy + r * math.sin(a1), cz + r * math.cos(a1))
            vv0 = t0v + (t1v - t0v) * k / n; vv1 = t0v + (t1v - t0v) * (k + 1) / n
            self.quad(p00, p01, p11, p10, [(t0u, vv0), (t1u, vv0), (t1u, vv1), (t0u, vv1)], c)


def write(path, m):
    o = ["PIE 3", "TYPE 200", "TEXTURE 0 page-16-droid-drives.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(m.p)]
    o += ["\t%.3f %.3f %.3f" % p for p in m.p]
    o.append("POLYGONS %d" % len(m.t))
    for (a, b, c, ua, ub, uc) in m.t:
        o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    open(path, "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")


HUB = (408 / 1024.0, 665 / 1024.0, 26 / 1024.0)
TREAD = ((381 + 1) / 1024.0, (645 + 1) / 1024.0, (386 - 1) / 1024.0, (686 - 1) / 1024.0)

HUBS = [(408.0, 570.0), (414.0, 665.0)]   # Radnaben auf page-16-droid-drives (1024er Seite): vorderes und hinteres gemaltes Rad
RTEX = 25.0


def vanilla_wheels(path):
    """Achsen (z, Radius) aus einem Vanilla-Radmodell: Naben-Texel auf den Seitenflaechen (Normale +x) -> Modellpunkt"""
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = int(L[0].split()[1]); tw = th = 1.0
    for l in L:
        p = l.split()
        if p and p[0] == "TEXTURE" and len(p) >= 5 and float(p[3]) > 0: tw, th = float(p[3]), float(p[4])
    i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
    P = np.array([list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)])
    j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
    found = []
    for k in range(m):
        p = L[j + 1 + k].split(); fl = int(p[0], 16); nv = int(p[1]); idx = list(map(int, p[2:2 + nv])); rest = p[2 + nv:]
        if fl & 0x4000: rest = rest[4:]
        uv = np.array([(float(rest[2 * q]), float(rest[2 * q + 1])) for q in range(nv)])
        uv = uv / [tw, th] * 1024 if ver == 2 else uv * 1024
        Q = P[idx]
        nrm = np.cross(Q[1] - Q[0], Q[2] - Q[0]); ln = np.linalg.norm(nrm)
        if ln < 1e-9: continue
        nrm /= ln
        if abs(nrm[0]) < 0.9 or Q[:, 0].mean() < 0: continue
        for t in range(1, nv - 1):
            tri = [0, t, t + 1]; U = uv[tri]; X = Q[tri]
            A = np.array([[U[1, 0] - U[0, 0], U[2, 0] - U[0, 0]], [U[1, 1] - U[0, 1], U[2, 1] - U[0, 1]]])
            if abs(np.linalg.det(A)) < 1e-9: continue
            Ai = np.linalg.inv(A)
            for hu, hv in HUBS:
                b = Ai @ np.array([hu - U[0, 0], hv - U[0, 1]])
                if b[0] < -0.02 or b[1] < -0.02 or b.sum() > 1.02: continue
                pt = X[0] + b[0] * (X[1] - X[0]) + b[1] * (X[2] - X[0])
                b2 = Ai @ np.array([hu + RTEX - U[0, 0], hv - U[0, 1]]); b3 = Ai @ np.array([hu - U[0, 0], hv + RTEX - U[0, 1]])
                p2 = X[0] + b2[0] * (X[1] - X[0]) + b2[1] * (X[2] - X[0]); p3 = X[0] + b3[0] * (X[1] - X[0]) + b3[1] * (X[2] - X[0])
                found.append((pt[2], (np.linalg.norm(p2 - pt) + np.linalg.norm(p3 - pt)) / 2))
    out = []
    for z, r in sorted(found):
        if out and abs(out[-1][0] - z) < 2.5: continue
        out.append((z, r))
    right = P[P[:, 0] > 0]
    return out, (right[:, 0].min(), right[:, 0].max()) if len(right) else (0.0, 0.0)


B = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8"))
P = json.load(open(os.path.join(ST, "propulsion.json"), encoding="utf-8"))
src = P.get("wheeled01-Scav") or P["wheeled01"]
p = json.loads(json.dumps(src))
p.update({"id": PID, "name": "Scavenger Wheels", "designable": 1, "type": "Wheeled"})
base = P.get("wheeled01", {})
for f in ("speed", "weight"):
    if f in base: p[f] = base[f]
p.pop("model", None)
P[PID] = p

n_body, counts = 0, {}
for bid, bd in B.items():
    ex = bd.get("propulsionExtraModels")
    if not isinstance(ex, dict) or "wheeled01" not in ex: continue
    ref = ex["wheeled01"].get("left")
    if ref and ref.lower() == "modtelwheels.pie":
        ex[PID] = {"left": "modtelwheels.pie"}; n_body += 1; counts[bid] = 8; continue
    rp = find(ref) if ref else None
    bp = find(bd.get("model", "")) if bd.get("model") else None
    if rp is None or bp is None: continue
    axles, (x_in, x_out) = vanilla_wheels(rp)
    m = Mesh()
    if axles and x_out > x_in:
        # Achsen wie das Vanilla-Rad dieses Rumpfes; Rad etwas kraeftiger als das gemalte (x1,1), steht auf dem Boden
        WW = (x_out - x_in) * 0.85; xc = (x_out + x_in) / 2.0
        for sgn in (-1.0, 1.0):
            for zk, r in axles:
                R = max(3.0, r * 1.1)
                m.wheel(sgn * xc, R, zk, R, WW, HUB, TREAD)
        n = len(axles)
    else:
        # kein Vanilla-Rad erkannt: Achsen nach der Rumpflaenge (wie vorher)
        W = points(rp); Bp = points(bp)
        R = max(3.0, (W[:, 1].max() - max(0.0, W[:, 1].min())) / 2.0 * 0.95)
        WW = R * 0.62
        xc = max(abs(W[:, 0].min()), W[:, 0].max()) - WW / 2.0
        zmin, zmax = Bp[:, 2].min(), Bp[:, 2].max()
        span = max(0.0, (zmax - zmin) - 1.8 * R)
        n = int(np.clip(round(span / (2.25 * R)) + 1, 2, 8))
        z0, z1 = zmin + 0.9 * R, zmax - 0.9 * R
        if z1 < z0: z0 = z1 = (zmin + zmax) / 2
        for sgn in (-1.0, 1.0):
            for k in range(n):
                zk = z0 + (z1 - z0) * k / max(1, n - 1)
                m.wheel(sgn * xc, R, zk, R, WW, HUB, TREAD)
    name = "msw_%s.pie" % re.sub(r"[^a-z0-9]+", "", bid.lower())
    write(os.path.join(CP, name), m)
    ex[PID] = {"left": name}
    n_body += 1; counts[bid] = n

json.dump(B, open(os.path.join(ST, "body.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
# Konstrukteur-Knopf: Modell eines mittleren Rumpfes
p["model"] = "msw_%s.pie" % "body5rec" if os.path.exists(os.path.join(CP, "msw_body5rec.pie")) else next(iter(f for f in os.listdir(CP) if f.startswith("msw_")), "prlwhl1.pie")
json.dump(P, open(os.path.join(ST, "propulsion.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if PID not in js:
    js = js.replace('\ttry { makeComponentAvailable("wheeled01-Scav", P); } catch (e) {}\n',
                    '\ttry { makeComponentAvailable("wheeled01-Scav", P); } catch (e) {}\n\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Scavenger Wheels (22.11. 23:16)\n' % PID, 1)
    open(M, "w", encoding="utf-8").write(js)
from collections import Counter
print("Scavenger Wheels (%s): %d Ruempfe, Achsen je Rumpf %s; Beispiele %s" % (PID, n_body, dict(sorted(Counter(counts.values()).items())),
      {k: counts[k] for k in ("Body1REC", "Body5REC", "Body11ABT", "Body14SUP") if k in counts}))
