"""mechslim.py OUT - (Wunsch 29.11. 00:29 "2 kleinere Varianten der Mechbeine erstellen. Vor allem duennere, schlankere Beine fuer kleine
mechs wie battletech Raven Nachbau.")
Zwei zusaetzliche Laufwerke neben "Mech Legs" (MechWalker, compbodies.py), gleicher Huehnergang (mechwhite.gait_legs, 4 Stufen Gehen ->
Rennen), aus denselben starren Teilen (Becken, Oberschenkel, Unterschenkel, Fuss):
  - "Light Mech Legs" (MechWalkerLight): 80 % Groesse, Ober-/Unterschenkel 60 % so dick, Fuesse schmaler
  - "Scout Mech Legs" (MechWalkerScout): 66 % Groesse, Schenkel nur 42 % so dick (Stelzen), schmale Zehen, Beine naeher zusammen -
    fuer kleine, schnelle Spaeh-Mechs
Duenner wird jedes Bein-Teil quer zu seiner eigenen Achse (Huefte -> Knie, Knie -> Knoechel), die Gelenke bleiben, wo sie sind; danach
alles gleichmaessig verkleinert (auch Gelenke, Schrittweite, Hub und Hueft-Anschluss - der Rumpf sitzt tiefer, die Fuesse rutschen nicht).
Werte: leichter, schneller, weniger Lebenspunkte als die Mech-Beine. Ab Start fuer alle (wie die Mech-Beine).
NACH compbodies.py (braucht MechWalker und mech_std.pie).   mechslim.py OUT"""
import sys, os, json, copy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mechwhite as mw

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
BD = os.path.join(OUT, "components", "bodies")

#   id, Name, Groesse, Schenkeldicke, Breite (x), Fussbreite, Fusshoehe, Beinabstand, Werte
VARIANTS = (
    ("MechWalkerLight", "Light Mech Legs", "bmechlt", 0.80, 0.60, 0.60, 0.70, 0.85, 0.92,
     dict(speed=95, weight=480, hitpointPctOfBody=170, buildPower=110, buildPoints=120)),
    ("MechWalkerScout", "Scout Mech Legs", "bmechsc", 0.66, 0.42, 0.45, 0.55, 0.75, 0.84,
     dict(speed=115, weight=300, hitpointPctOfBody=110, buildPower=80, buildPoints=90)),
)

J0 = {k: np.array(getattr(mw, k), float) for k in ("J_HIP", "J_KNEE", "J_ANKLE")}
G0 = {k: getattr(mw, k) for k in ("GAIT_STRIDE", "GAIT_RUN_STRIDE", "GAIT_CROUCH", "GAIT_ZC", "GAIT_LIFT", "GAIT_KICK", "GAIT_REACH", "GAIT_BOB")}


def make_xform(s, kt, kx, kfw, kfh, spread):
    def xform(P, part, side):
        out = P.copy()
        for sd in (1.0, -1.0):
            for nm, a, b in (("thigh", J0["J_HIP"], J0["J_KNEE"]), ("shin", J0["J_KNEE"], J0["J_ANKLE"])):
                m = (part == nm) & (side == sd)
                if not m.any():
                    continue
                u = (b - a) / np.linalg.norm(b - a)
                zy = P[m][:, [2, 1]] - a
                along = zy @ u
                perp = zy - np.outer(along, u)
                zy2 = a + np.outer(along, u) + perp * kt
                out[np.where(m)[0], 2] = zy2[:, 0]; out[np.where(m)[0], 1] = zy2[:, 1]
                cx = P[m][:, 0].mean()
                out[np.where(m)[0], 0] = cx + (P[m][:, 0] - cx) * kx
            m = (part == "foot") & (side == sd)
            if m.any():
                cx = P[m][:, 0].mean(); y0 = P[m][:, 1].min()
                out[np.where(m)[0], 0] = cx + (P[m][:, 0] - cx) * kfw
                out[np.where(m)[0], 1] = y0 + (P[m][:, 1] - y0) * kfh
        m = part == "pelvis"
        if m.any():
            c = P[m].mean(0)
            k = (1.0 + kt) / 2.0
            out[np.where(m)[0], 1] = c[1] + (P[m][:, 1] - c[1]) * k
            out[np.where(m)[0], 2] = c[2] + (P[m][:, 2] - c[2]) * k
        out[:, 0] *= spread          # Beine naeher zusammen
        return out * s
    return xform


def set_gait(s):
    for k, v in J0.items():
        setattr(mw, k, v * s)
    for k, v in G0.items():
        setattr(mw, k, (v * s) if not isinstance(v, tuple) else tuple(x * s for x in v))


src = os.path.join(BD, "mech_std.pie")
_, lv_std = mw.parse(open(src, encoding="latin-1").read())
P = json.load(open(os.path.join(ST, "propulsion.json"), encoding="utf-8"))
base = P.get("MechWalker")
if base is None:
    raise SystemExit("mechslim: MechWalker fehlt (compbodies.py vorher)")
made = []
for pid, name, stem, s, kt, kx, kfw, kfh, spread, vals in VARIANTS:
    set_gait(s)
    std_name, run_name = stem + "_std.pie", stem + "_run.pie"
    mw.gait_legs(copy.deepcopy(lv_std[0]), std_name, run_name, make_xform(s, kt, kx, kfw, kfh, spread), hip=(0.0, 3.0 * s, 54.0 * s))
    w = dict(base)
    w.update({"id": pid, "name": name, "model": std_name, "walkerModel": std_name,
              "gaitStride": int(round(G0["GAIT_STRIDE"] * s)), "gaitRunStride": int(round(G0["GAIT_RUN_STRIDE"] * s))})
    w.update(vals)
    P[pid] = w
    made.append("%s (%s, %d %%)" % (pid, name, round(s * 100)))
set_gait(1.0)
json.dump(P, open(os.path.join(ST, "propulsion.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
for pid, *_ in VARIANTS:
    if '"%s"' % pid not in js:
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                        '\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // schlanke Mech-Beine (29.11.)\n' % pid, 1)
open(M, "w", encoding="utf-8").write(js)
print("Schlanke Mech-Beine: " + ", ".join(made))
