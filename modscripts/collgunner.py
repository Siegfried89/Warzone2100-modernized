"""collgunner.py OUT - (Wunsch 23.11. 02:16) "Der Kollektiv-Low-Poly-Soldat soll als Schuetze (wie die Scavenger auf ihren Autos und
Pickups) auch als Waffenaufsatz anbringbar sein - nur dass dieser kein MG mehr ist, sondern rote Laser verschiesst. Den koennte man zum
Beispiel cool aus einem dieser Mechs ganz oben als Waffenplatz herausgucken lassen."
 - Turm-Sockel gunner3dcol.pie: der Kollektiv-Krieger (Rodin, Low-Poly) in der Ziel-Haltung aus fireknee3dcol-aim (Bild 8 fest
   eingebacken), ohne Gewehr und Muendungsfeuer, normale Infanteriegroesse, Fuesse am Anschlusspunkt; er dreht sich mit dem Turm.
   Der Dateiname passt zu *3dcol* - glowlevels.py gibt ihm das rot leuchtende Auge wie allen Kollektiv-Kriegern.
 - Waffe gunlaser3dcol.pie: sein Gewehr, um den Griff schwenkbar (Hoehenrichtung), Muendungspunkt an der Laufspitze.
 - Geschoss modredlaser.pie: rote Laserbolzen (Form wie der Puls-Laser, rote Bolzen-Grafik der Vanilla-Effektseite page-18).
 - Waffe CollectiveLaserGunner "Collective Laser Gunner": Werte wie der Flashlight-Cyborg-Laser, passt auf jeden Rumpf und jeden Turm-Platz,
   fuer alle Spieler ab Spielbeginn baubar.
NACH rodinscav.py --lp und infmaps.py (liest die _lp-Fassung, sonst die normale), VOR arty.py / glowlevels.py.   collgunner.py OUT"""
import sys, os, json, copy, math
import numpy as np

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
CB = os.path.join(OUT, "components", "bodies"); CW = os.path.join(OUT, "components", "weapons"); EF = os.path.join(OUT, "effects")
os.makedirs(CW, exist_ok=True); os.makedirs(EF, exist_ok=True)
BASE_EFF = "/tmp/claude-0/cmp/base/effects"


def R(axis, a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return {"x": np.array([[1, 0, 0], [0, c, -s], [0, s, c]]), "y": np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]),
            "z": np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])}[axis]


def parse_levels(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    first = next(i for i, l in enumerate(L) if l.startswith("LEVEL "))
    head = [l for l in L[:first] if l.split() and l.split()[0] in ("TEXTURE", "NORMALMAP", "SPECULARMAP")]
    levels, cur = [], None
    for l in L[first:]:
        if l.startswith("LEVEL "): cur = [l]; levels.append(cur)
        elif cur is not None: cur.append(l)
    out = []
    for lv in levels:
        pts, pol, anim, typ = [], [], [], None
        k = 0
        while k < len(lv):
            t = lv[k].split()
            if t and t[0] == "TYPE": typ = t[1]
            elif t and t[0] == "POINTS":
                nn = int(t[1]); pts = [list(map(float, lv[k + 1 + q].split()[:3])) for q in range(nn)]; k += nn
            elif t and t[0] == "POLYGONS":
                nn = int(t[1]); pol = [lv[k + 1 + q].split() for q in range(nn)]; k += nn
            elif t and t[0] == "ANIMOBJECT":
                nf = int(t[3]); anim = [list(map(float, lv[k + 1 + q].split())) for q in range(nf)]; k += nf
            k += 1
        out.append((np.array(pts), pol, anim, typ))
    return head, out


def bake(pts, anim, frame):
    """Ebenen-Animation wie die Engine (levelAnimMatrix): Verschiebung, Drehung um x/y/z, Massstab"""
    if not anim: return pts
    _, px, py, pz, rx, ry, rz, sx, sy, sz = anim[min(frame, len(anim) - 1)]
    pos = np.array([px, pz, py]) / 1000.0
    pitch, direc, roll = (math.radians(-v / 1000.0) for v in (rx, rz, ry))
    M = R("x", math.degrees(pitch)) @ R("y", math.degrees(direc)) @ R("z", math.degrees(roll)) @ np.diag([sx, sy, sz])
    return pts @ M.T + pos


def write(path, head, pts, pol, conns):
    gl = ["PIE 3", "TYPE 200"] + head + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    gl += ["\t%.4f %.4f %.4f" % tuple(q) for q in pts]
    gl.append("POLYGONS %d" % len(pol))
    gl += ["\t" + " ".join(p) for p in pol]
    gl.append("CONNECTORS %d" % len(conns))
    gl += ["\t%d %d %d" % c for c in conns]
    open(path, "w", encoding="latin-1", newline="").write("\n".join(gl) + "\n")


src = None
for nm in ("fireknee3dcol-aim_lp.pie", "fireknee3dcol-aim.pie"):
    if os.path.exists(os.path.join(CB, nm)): src = os.path.join(CB, nm); break
if src is None:
    raise SystemExit("collgunner: fireknee3dcol-aim fehlt (rodinscav.py --char coll)")
head, levels = parse_levels(src)
FRAME = 8
FEET = -1.0                      # Fuesse knapp unter dem Anschlusspunkt (steht auf dem Rumpf, schwebt nicht)
body_pts, body_pol, rifle = [], [], None
for li, (pts, pol, anim, typ) in enumerate(levels):
    if len(pts) == 0 or (typ is not None and typ != "200"): continue        # Leucht-Ebenen (Augen) setzt glowlevels.py neu
    q = bake(pts, anim, FRAME)
    if len(pts) > 200 and li > 0:                                           # Gewehr
        rifle = (q, pol); continue
    if q[:, 2].min() < -9.5 and len(pts) < 40: continue                     # Muendungsfeuer vor dem Gewehr
    base = len(body_pts); body_pts += list(q)
    for p in pol:
        c = int(p[1]); body_pol.append(p[:2] + [str(base + int(v)) for v in p[2:2 + c]] + p[2 + c:])
if rifle is None:
    raise SystemExit("collgunner: Gewehr-Ebene nicht gefunden")
body_pts = np.array(body_pts)
lift = np.array([0.0, FEET - body_pts[:, 1].min(), 0.0])
body_pts = body_pts + lift
rq, rpol = rifle
rq = rq + lift
# Schwenkpunkt: hinterer Griff des Gewehrs (30 % vor dem Kolben), auf ganze Einheiten gerundet - Sockel-Anschluss und Gewehr passen genau
zmin, zmax = rq[:, 2].min(), rq[:, 2].max()
piv = np.round(np.array([rq[:, 0].mean(), rq[:, 1].mean(), zmax - 0.30 * (zmax - zmin)]))
rq = rq - piv
tip = rq[rq[:, 2] <= rq[:, 2].min() + 0.4].mean(0)       # Laufspitze (vorn ist -z)
write(os.path.join(CB, "gunner3dcol.pie"), head, body_pts, body_pol, [(piv[0], piv[2], piv[1])])
write(os.path.join(CW, "gunlaser3dcol.pie"), head, rq, rpol, [(round(tip[0]), round(tip[2]), round(tip[1]))])

# rote Laserbolzen: Form des Puls-Laser-Geschosses, rote Bolzen-Grafik (page-18-fx, u 20..39)
pl = None
for f in os.listdir(BASE_EFF):
    if f.lower() == "fxplammo.pie": pl = open(os.path.join(BASE_EFF, f), encoding="latin-1").read()
if pl is None:
    raise SystemExit("collgunner: fxplammo.pie fehlt")
pl = pl.replace("59 159 40 159 40 152", "39 159 20 159 20 152").replace("59 159 40 152 59 152", "39 159 20 152 39 152")
if "39 159 20 159" not in pl:
    raise SystemExit("collgunner: fxplammo.pie hat andere Texturkoordinaten")
open(os.path.join(EF, "modredlaser.pie"), "w", encoding="latin-1", newline="").write(pl)

# Werte
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
Wp = J("weapons")
w = copy.deepcopy(Wp["Cyb-Wpn-Laser"])
w.update({"id": "CollectiveLaserGunner", "name": "Collective Laser Gunner", "model": "gunlaser3dcol.pie", "mountModel": "gunner3dcol.pie",
          "flightGfx": "modredlaser.pie", "muzzleGfx": "FXLasRot.PIE", "hitGfx": "FXLENFL.PIE", "missGfx": "FXLENFL.PIE",
          "designable": 1, "rotate": 360, "minElevation": -30, "maxElevation": 75, "recoilValue": 3, "faceInFlight": 1})
Wp["CollectiveLaserGunner"] = w
json.dump(Wp, open(os.path.join(ST, "weapons.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "CollectiveLaserGunner" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { makeComponentAvailable("CollectiveLaserGunner", P); } catch (e) {}   // Kollektiv-Laserschuetze als Waffenaufsatz (23.11. 02:16)\n', 1)
    open(M, "w", encoding="utf-8").write(js)
print("Kollektiv-Laserschuetze: %s -> gunner3dcol.pie (%d Punkte) + gunlaser3dcol.pie (%d Punkte), Schwenkpunkt %s, Muendung %s, Geschoss modredlaser.pie"
      % (os.path.basename(src), len(body_pts), len(rq), piv.astype(int).tolist(), np.round(tip, 1).tolist()))
